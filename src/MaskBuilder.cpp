#include "MaskBuilder.hpp"

#include "Parallel.hpp"
#include "Smoothing.hpp"
#include "Unseen.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace maskbuilder
{
QString
Rule::summary(SkyFrame frame) const
{
    const QString lon = skyframe::lonName(frame),
                  lat = skyframe::latName(frame);
    QString text;
    switch (type)
    {
        case RuleType::Threshold:
            text = QString("Threshold %1 to %2")
                       .arg(lo, 0, 'g', 5)
                       .arg(hi, 0, 'g', 5);
            break;
        case RuleType::GalacticCut:
            text = QString("Galactic cut |b| >= %1°").arg(latitude, 0, 'g', 4);
            break;
        case RuleType::Disc:
            text = QString("Disc (%1, %2) = (%3°, %4°), r = %5°, %6")
                       .arg(lon, lat)
                       .arg(this->lon, 0, 'g', 4)
                       .arg(this->lat, 0, 'g', 4)
                       .arg(radius, 0, 'g', 4)
                       .arg(keepInside ? "keep inside" : "cut out");
            break;
        case RuleType::Detect:
            text = QString("Detect > %1σ%2%3, %4")
                       .arg(sigma, 0, 'g', 4)
                       .arg(minBlob > 0 ? QString(", min blob %1").arg(minBlob)
                                        : QString())
                       .arg(growPixels > 0
                                ? QString(", grow %1").arg(growPixels)
                                : QString())
                       .arg(keepDetected ? "keep detected" : "cut out");
            break;
    }
    return text;
}

namespace
{
std::vector<uint8_t>
dilate(const std::vector<uint8_t> &flagged, const Healpix_Base &base, int rings)
{
    std::vector<uint8_t> out(flagged);

    if (rings <= 0)
        return out;

    fix_arr<int, 8> neighbors;

    for (int r = 0; r < rings; ++r)
    {
        std::vector<uint8_t> next(out);

        for (long i = 0; i < long(out.size()); ++i)
        {
            if (out[size_t(i)])
                continue;

            base.neighbors(i, neighbors);

            for (int k = 0; k < 8; ++k)
            {
                if (neighbors[k] < 0)
                    continue;

                // Is the neighbor flagged? If so, flag this pixel in the next
                // iteration. We don't want to flag it in this iteration,
                // because that would cause the dilation to grow by more than
                // one ring in a single iteration.
                if (out[size_t(neighbors[k])] != 0)
                {
                    next[size_t(i)] = 1;
                    break;
                }
            }
        }

        out = std::move(next);
    }

    return out;
}

std::vector<uint8_t>
removeSmallBlobs(const std::vector<uint8_t> &flagged, const Healpix_Base &base,
                 int minBlob)
{
    std::vector<uint8_t> out(flagged);
    if (minBlob <= 1)
        return out;

    std::vector<uint8_t> visited(flagged.size(), 0);
    std::vector<long> stack, blob;
    fix_arr<int, 8> neighbors;

    for (long start = 0; start < long(flagged.size()); ++start)
    {
        if (!flagged[size_t(start)] || visited[size_t(start)])
            continue;

        // Flood fill: collect every flagged pixel connected to `start`
        blob.clear();
        stack.push_back(start);
        visited[size_t(start)] = 1;
        while (!stack.empty())
        {
            const long p = stack.back();
            stack.pop_back();
            blob.push_back(p);

            base.neighbors(int(p), neighbors);
            for (int k = 0; k < 8; ++k)
            {
                const long n = neighbors[k];
                if (n < 0 || !flagged[size_t(n)] || visited[size_t(n)])
                    continue;
                visited[size_t(n)] = 1;
                stack.push_back(n);
            }
        }

        if (long(blob.size()) < minBlob)
            for (long p : blob)
                out[size_t(p)] = 0;
    }
    return out;
}

// clang-format off
// k-sigma clipping is a standard way to detect outliers in a distribution. The algorithm is as follows:
// 1. Compute μ and σ over all seen pixels.
// 2. Flag pixels with |x − μ| > kσ.
// 3. Recompute μ and σ over only the unflagged pixels, so the foreground no longer inflates σ.
// 4. Re-flag using the new, tighter σ.
// 5. Repeat until the flagged set stops changing, or until a maximum such as 10 to 20 iterations. The cap guards against a rare oscillation.
// clang-format on
std::vector<uint8_t>
detectSigmaClip(const float *m, long npix, double sigma)
{

    if (npix <= 0 || sigma <= 0.0)
        return {};

    std::vector<uint8_t> flagged(size_t(npix), 0);

    for (int iter = 0; iter < 20; ++iter)
    {
        double sum = 0.0;
        double var = 0.0;
        long nseen = 0;
        long newly = 0;

        for (long i = 0; i < npix; i++)
        {
            if (!isSeen(m[i]) || flagged[size_t(i)])
                continue;

            sum += m[i];
            nseen++;
        }

        if (nseen == 0)
            break;

        const double mean = sum / nseen;

        for (long i = 0; i < npix; ++i)
        {
            if (!isSeen(m[i]) || flagged[size_t(i)])
                continue;

            const double diff = m[i] - mean;
            var += diff * diff;
        }

        var /= nseen;

        const double stddev = std::sqrt(var);

        if (stddev <= 0.0)
            break;

        for (long i = 0; i < npix; ++i)
        {
            if (!isSeen(m[i]) || flagged[size_t(i)])
                continue;

            const double diff = std::abs(m[i] - mean);
            if (diff > sigma * stddev)
            {
                flagged[size_t(i)] = 1;
                newly++;
            }
        }

        if (newly == 0)
            break;
    }

    return flagged;
}
} // namespace

Result
build(const Healpix_Map<float> &map, SkyFrame frame,
      const std::vector<Rule> &rules, double apodFwhmDeg)
{
    Result result;
    const long npix = long(map.Npix());
    const Healpix_Base base(int(map.Nside()), map.Scheme(), SET_NSIDE);

    // Rotation to Galactic for the galactic cut, centre vectors for discs
    const auto toGal = skyframe::rotation(frame, SkyFrame::Galactic);
    const float *m   = &map[0];

    std::vector<uint8_t> keep(size_t(npix), 1);
    bool first = true;
    for (const Rule &rule : rules)
    {
        if (!rule.enabled)
            continue;

        std::vector<uint8_t> r(size_t(npix), 1);
        switch (rule.type)
        {
            case RuleType::Threshold:
                parallel::forRange(npix, [&](long begin, long end)
                {
                    for (long i = begin; i < end; ++i)
                        r[size_t(i)] = isSeen(m[i]) && m[i] >= rule.lo
                                       && m[i] <= rule.hi;
                });
                break;
            case RuleType::GalacticCut:
            {
                const double zmax
                    = std::sin(rule.latitude * std::numbers::pi / 180.0);
                parallel::forRange(npix, [&](long begin, long end)
                {
                    for (long i = begin; i < end; ++i)
                    {
                        const vec3 v      = base.pix2vec(i);
                        const QVector3D g = skyframe::apply(
                            toGal,
                            QVector3D(float(v.x), float(v.y), float(v.z)));
                        r[size_t(i)] = std::abs(double(g.z())) >= zmax;
                    }
                });
                break;
            }
            case RuleType::Disc:
            {
                const double lo = rule.lon * std::numbers::pi / 180.0;
                const double la = rule.lat * std::numbers::pi / 180.0;
                const vec3 c(std::cos(la) * std::cos(lo),
                             std::cos(la) * std::sin(lo), std::sin(la));
                const double cosR
                    = std::cos(rule.radius * std::numbers::pi / 180.0);
                parallel::forRange(npix, [&](long begin, long end)
                {
                    for (long i = begin; i < end; ++i)
                    {
                        const bool inside = dotprod(base.pix2vec(i), c) >= cosR;
                        r[size_t(i)]      = rule.keepInside ? inside : !inside;
                    }
                });
                break;
            }
            case RuleType::Detect:
            {
                if (rule.sigma <= 0.0)
                {
                    result.error = "Detect: sigma must be positive";
                    return result;
                }
                // Flag outliers, then drop speckle, then grow what is left
                std::vector<uint8_t> det = detectSigmaClip(m, npix, rule.sigma);
                if (rule.minBlob > 1)
                    det = removeSmallBlobs(det, base, rule.minBlob);
                if (rule.growPixels > 0)
                    det = dilate(det, base, rule.growPixels);
                // `r` means "keep"; unseen pixels are always dropped
                parallel::forRange(npix, [&](long begin, long end)
                {
                    for (long i = begin; i < end; ++i)
                        r[size_t(i)]
                            = isSeen(m[i])
                              && (rule.keepDetected ? det[size_t(i)] != 0
                                                    : det[size_t(i)] == 0);
                });
                break;
            }
        }

        if (first)
            keep = std::move(r);
        else
            for (long i = 0; i < npix; ++i)
            {
                uint8_t &k = keep[size_t(i)];
                switch (rule.combine)
                {
                    case Combine::And:
                        k = k && r[size_t(i)];
                        break;
                    case Combine::Or:
                        k = k || r[size_t(i)];
                        break;
                    case Combine::Subtract:
                        k = k && !r[size_t(i)];
                        break;
                }
            }
        first = false;
    }

    auto out = std::make_shared<Healpix_Map<float>>(map.Nside(), map.Scheme(),
                                                    SET_NSIDE);
    float *w = &(*out)[0];
    for (long i = 0; i < npix; ++i)
        w[i] = keep[size_t(i)] ? 1.0f : 0.0f;

    if (apodFwhmDeg > 0.0)
    {
        SmoothOptions o;
        o.fwhmRad    = apodFwhmDeg * std::numbers::pi / 180.0;
        o.iterations = 1;
        o.lmax = int(std::min<long>(3 * map.Nside() - 1,
                                    long(8.0 * 180.0 / apodFwhmDeg) + 64));
        o.keepUnseen         = false;
        const SmoothResult s = smoothMap(*out, o);
        if (!s.map)
        {
            result.error = "Apodization failed: " + s.error;
            return result;
        }
        // A straight edge is at 0.5 after smoothing: starting there keeps the
        // mask from growing and the taper reaches 1 inside
        const float *sm = &(*s.map)[0];
        for (long i = 0; i < npix; ++i)
            w[i] = std::clamp(2.0f * sm[i] - 1.0f, 0.0f, 1.0f);
    }

    double s1 = 0.0, s2 = 0.0, s4 = 0.0;
    for (long i = 0; i < npix; ++i)
    {
        const double v = w[i];
        s1 += v;
        s2 += v * v;
        s4 += v * v * v * v;
    }
    result.fsky  = s1 / npix;
    result.fsky2 = s2 / npix;
    result.fsky4 = s4 / npix;
    result.mask  = std::move(out);
    return result;
}
} // namespace maskbuilder
