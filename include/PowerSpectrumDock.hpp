#pragma once

#include "OpenMap.hpp"
#include "healpix_map.h"

#include <QColor>
#include <QDockWidget>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>
#include <vector>

namespace master
{
struct Result;
}

class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QPushButton;
class QQuickView;
class View;
class QCheckBox;
class QProgressBar;
class QToolButton;
class QTimer;
struct PowerSpectrumJob;
struct PixelWindow;

struct Spectra
{
    // Effective multipoles when these are bandpowers (a mask-corrected
    // spectrum); empty when the vectors hold C_l for l = 0, 1, 2, ...
    std::vector<double> ell;
    std::vector<double> TT, EE, BB, TE, TB, EB;
};

// How to correct the spectra for the masks applied to the map
struct MaskCorrection
{
    bool enabled            = false;
    int apodization         = 0;   // 0 none, 1 C1, 2 C2, 3 Smooth
    double apodizationScale = 2.0; // degrees
    int bandwidth           = 16;  // multipoles per bandpower
    bool purifyE            = false;
    bool purifyB            = false;
    // Which masks weight the temperature: -1 the enabled masks, i the mask
    // number i of the tab alone
    int tMask               = -1;
    // The same for Q and U; -2 uses the temperature's weights
    int polMask             = -2;

    bool operator==(const MaskCorrection &) const = default;
};

// What the computation needs to know about a map
struct PowerSpectrumInput
{
    QString path; // FITS file the map came from (looked at for Q / U columns)
    int hdu = 0;  // 1-based HDU of the map; 0 = unknown
    std::shared_ptr<Healpix_Map<float>> map; // fallback / intensity-only map
    bool maskActive = false;                 // a mask is applied in the view
    // The weight of every pixel (the enabled masks), in the map's pixel
    // order; empty when no mask is applied
    std::shared_ptr<const std::vector<float>> weights;
    // The weight of Q and U when the polarization has its own mask; null when
    // it uses `weights`
    std::shared_ptr<const std::vector<float>> weightsPol;
    MaskCorrection correction;
};

// Dockable power spectrum plot. It follows the current tab: each map keeps its
// own result, and nothing is recomputed until "Compute" is pressed.
class PowerSpectrumDock : public QDockWidget
{
    Q_OBJECT
public:
    explicit PowerSpectrumDock(QWidget *parent = nullptr);

    // The map the dock shows (null when there is none)
    void setView(View *view);
    // The open maps, to compare their spectra with the current one
    void setOpenMapsProvider(std::function<QList<OpenMap>()> provider)
    {
        m_openMaps = std::move(provider);
    }

    // Plot colors (also set from the settings dialog)
    void setPlotColors(const QColor &background, const QColor &foreground,
                       const QColor &line);

    // Re-reads the theory spectrum setting and redraws (after the settings
    // dialog saved)
    void refreshTheory();

    // Drops what was stored for a view that is going away
    void forget(const View *view);

signals:
    // The user picked a plot color in the dock
    void plotColorsChanged(const QColor &background, const QColor &foreground,
                           const QColor &line);

private:
    struct Result
    {
        Spectra spectra;
        bool unseen     = false; // some pixels were UNSEEN / NaN (zeroed)
        bool maskActive = false;
        int hdu         = 0;
        int column      = 0;
        int iterations  = 0; // refinement rounds used
        int lmaxMode    = 1; // the choice of the lmax combo (not the lmax)
        int lmax        = 0;
        int lmaxWanted  = 0; // what the lmax combo asked for (lmax may be less)
        int nside       = 0;
        // The mask correction that was applied (corrected == false: none)
        bool corrected  = false;
        MaskCorrection correction;
        double fsky      = 0.0;
        double fskyPol   = 0.0;   // of the polarization mask
        bool polMasked   = false; // Q and U had a mask of their own
        double condition = 1.0;
        QStringList notes; // what was ignored or limited
        // Bandpower windows, to bin a theory spectrum the same way
        std::shared_ptr<const master::Result> master;
    };

    void initUI();
    MaskCorrection currentCorrection() const;
    void compute();
    void cancel();
    void updateProgress();
    void refresh();
    void updatePlot(const Spectra &spectra, bool keepRange = false);
    void applyPlotColors();
    void replot(bool keepRange = false);
    // The spectra of a result as shown: corrected for the pixel window of its
    // nside when that is ticked
    Spectra shown(const Result &result) const;
    // False (with a message) when the pixel window of the current map's nside
    // is not available
    bool pixelWindowAvailable();
    // The beam B_l (T and P) for l = 0..lmax: the file's, or the Gaussian
    // one; throws std::runtime_error
    PixelWindow beam(int lmax) const;
    void chooseBeamFile();
    void updateBeamButton();
    void buildCompareMenu();
    // Without a path the user is asked for the file; `unit` (0 = C_l, 1 = D_l,
    // -1 = ask) answers the question of what the values are
    void loadExternalCurve(const QString &path = QString(), int unit = -1);
    // TT cross-spectrum of the current map and `other`, added as a curve
    void computeCrossSpectrum(View *other);
    QString titleOf(const View *view) const;
    void pickPlotColor(QPushButton *button, QColor &color,
                       const QString &title);
    void showColorOnButton(QPushButton *button, const QColor &color);
    void exportCsv(const QString &path = QString());
    void exportImage();

private:
    QPointer<View> m_view;
    QHash<const View *, Result> m_results;

    // Comparison: other open maps (by view) and curves loaded from files
    struct External
    {
        QString name;
        Spectra spectra; // C_l, NaN where the file has no value
        bool enabled = true;
    };
    std::function<QList<OpenMap>()> m_openMaps;
    QSet<const View *> m_compareViews;
    QList<External> m_external;
    // The theoretical spectrum shown with Compare > Theory (cached per source)
    const Spectra *theorySpectra();
    bool m_theoryOn     = false;
    bool m_theoryLoaded = false;
    QString m_theoryKey; // what m_theory was loaded from
    QString m_theoryName;
    Spectra m_theory;
    QComboBox *m_modeCombo   = nullptr;
    QCheckBox *m_commonCheck = nullptr; // limit all curves to a shared l range
    QToolButton *m_compareButton = nullptr;
    QSet<const View *> m_busy;
    // The running computation of each busy view (progress, cancel flag)
    QHash<const View *, std::shared_ptr<PowerSpectrumJob>> m_jobs;
    QTimer *m_progressTimer = nullptr;
    QList<QWidget *> m_plotRows; // plot controls, shown with the plot

    QQuickView *m_chartView     = nullptr;
    QWidget *m_chartContainer   = nullptr;
    QLabel *m_statusLabel       = nullptr;
    QLabel *m_warningLabel      = nullptr;
    QComboBox *m_spectrumCombo  = nullptr;
    QComboBox *m_accuracyCombo  = nullptr;
    QComboBox *m_lmaxCombo      = nullptr;
    QGroupBox *m_maskGroup      = nullptr; // the mask correction options
    QWidget *m_maskOptions      = nullptr; // its contents, shown when checked
    QComboBox *m_apodCombo      = nullptr;
    QDoubleSpinBox *m_apodScale = nullptr;
    QComboBox *m_bandwidthCombo = nullptr;
    QCheckBox *m_purifyECheck   = nullptr;
    QCheckBox *m_purifyBCheck   = nullptr;
    QCheckBox *m_binTheoryCheck = nullptr;
    QCheckBox *m_pixwinCheck    = nullptr;    // divide the spectra by w_l^2
    QCheckBox *m_pixwinTheoryCheck = nullptr; // multiply the theory by w_l^2
    QCheckBox *m_beamCheck         = nullptr; // divide the spectra by B_l^2
    QCheckBox *m_beamTheoryCheck   = nullptr; // multiply the theory by B_l^2
    QDoubleSpinBox *m_beamFwhm     = nullptr; // Gaussian beam, arcmin
    QPushButton *m_beamFileButton  = nullptr;
    QString m_beamFile; // the beam file ("" = Gaussian)
    std::shared_ptr<const PixelWindow> m_beamLoaded; // its beam, when read
    QLabel *m_maskHint        = nullptr;
    QComboBox *m_tMaskCombo   = nullptr; // masks that weight T
    QComboBox *m_polMaskCombo = nullptr; // ... and Q, U
    void fillMaskCombos();
    QLabel *m_infoLabel         = nullptr;
    QComboBox *m_quantityCombo  = nullptr; // what the y axis shows
    QCheckBox *m_logXCheck      = nullptr;
    QCheckBox *m_logYCheck      = nullptr;
    QToolButton *m_exportButton = nullptr;
    QPushButton *m_bgButton     = nullptr;
    QPushButton *m_fgButton     = nullptr;
    QPushButton *m_lineButton   = nullptr;
    QColor m_plotBackground;
    QColor m_plotForeground;
    QColor m_plotLine;
    QPushButton *m_computeButton = nullptr;
    QProgressBar *m_progressBar  = nullptr;
    QLabel *m_progressLabel      = nullptr;
    bool m_plotLoaded            = false;
};
