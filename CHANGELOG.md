# CHANGELOG

## 0.1.1

### Harmonic upgrade
- Change Resolution can raise the nside (up to 8192) through the harmonics.
  The map stays band-limited at the input's l max, so the result is a smooth
  interpolation. The pixel-average method remains downgrade-only.

### Harmonic downgrade
- Change Resolution through the harmonics removes the mean of the map before
  the transform and puts it back after, as HEALPix's udgrade_harmonic does.
  UNSEEN pixels count as the mean instead of as zero, which removes the ringing
  at the edge of a mask on maps with an offset.

### Eigen
- hpvis now depends on Eigen (header-only). The mode-coupling matrix inverse
  and the bandpower windows of the mask correction use Eigen's LU and matrix
  products instead of hand-written loops.

### Map texture format
- Settings > General > *Map texture format* chooses how map values are stored
  on the GPU: 32-bit float (default, exact), 16-bit float, 16-bit normalized or
  8-bit normalized. The smaller ones cut video memory and run on older GPUs, at
  the cost of color precision. Applies to maps opened afterwards.

### Beam correction
- The power spectrum dock can divide the spectra by a beam window B_ℓ² (a
  Gaussian of a given FWHM, or a beam file) or multiply the theory by it.

### Pixel window
- The HEALPix pixel window functions (temperature and polarization, nside 2 to
  8192, as healpy's `pixwin`) are bundled. The power spectrum dock can divide
  the spectra by them (Pixel window), or multiply the theory (Theory pixel
  window); Random Map can apply them to the CMB it draws.

### Theory spectrum
- Settings > Theory: the Planck 2018 cosmological parameters (base ΛCDM, running,
  r, n_t, N_eff, Σm_ν, Ωk, w0, wa, T_cmb, Y_He) can be edited, with a Reset button. Other values than the
  defaults compute the lensed TT, TE, EE and BB spectra with CLASS (vendored in
  `thirdparty/class_public`) and cache them.

### Multipole filter
- Tools > Maps > Multipole Filter keeps or removes a range of multipoles
  (low-pass, high-pass, band-pass, band-stop) with a sharp, cosine or Gaussian
  edge, for T or for T, Q and U, with a plot of the window f(l).

## 0.1.0

First development release.

### NumPy files
- `.npz` files open like FITS files. The toolbar shows an Array chooser (the
  FITS HDU one) with the arrays that hold a map, and a Row chooser (the
  column one) for 2-D arrays; for a `.npy` file only the Row chooser is shown.
  Masks, map operations, `--info`, `--stats`, `--hdu` and `--column` work with
  them too. Needs libzip.
- Arrays of a `.npz` over 4 GiB are not loaded until you confirm.

### Rendering
- Zoom out to 10%: the wheel, pinch and View > Zoom now go below 100%, which
  shrinks the map inside the window. View > Zoom levels set the zoom
  absolutely.
- Pixel numbers: View > Pixel Grid > Show Pixel Numbers labels the pixels of the
  grid with their index in the map's pixel ordering, where they are big enough
  on screen to hold the label.
- Add colorbar tick label antialiasing.
- Pixel grid overlay: View > Pixel Grid draws the boundaries of the HEALPix
  pixels of any nside (rounded to a power of two, 1 to 8192, independent of
  the map's own nside), with its own color, and `--pixel-grid NSIDE` on the
  command line. The lines fade out when the pixels get smaller than a few
  screen pixels.
- Overlay text (color bar labels, graticule labels) is rasterized with
  antialiasing, which the GL paint engine did not apply on a surface without
  multisampling.
- GPU Mollweide projection of HEALPix maps, computed per pixel in a fragment
  shader (inverse projection plus HEALPix pixel lookup).
- Eleven projections (Mollweide, Hammer, Equirectangular, Mercator, Sinusoidal,
  Lambert cylindrical, Gall-Peters, Orthographic, Azimuthal equidistant,
  Gnomonic, Stereographic), all with north up and longitude increasing to the left. The
  disk projections are drawn as true circles, and the cursor readout,
  graticule labels, zoom-to-region and the minimap follow the projection.
- Support for both RING and NESTED pixel ordering, selectable from
  View > Pixel Ordering.
- Longitude increases to the left, matching healpy.
- Pixels are looked up with integer math (`texelFetch`) so large `nside`
  values stay exact.
- The map is stored as a 12-layer 2D array texture, one `nside` x `nside` layer
  per HEALPix base face, for both RING and NESTED files. The shader finds the
  face and (x, y) of a pixel directly, so it needs no pixel numbers or
  ordering-specific code, and `nside` up to 8192 is accepted (limited by the
  GPU's maximum texture size). nside 8192 needs 3.2 GB of video memory; if the
  GPU cannot allocate it, a message is shown instead of loading the map.
  Masks use the same layout. The faces are spread over several textures of at
  most 1 GiB each, because some drivers (Mesa on Intel) refuse a single larger
  texture even when there is plenty of memory.
- Streaming for large maps: maps with an nside above a limit (Settings >
  General > Large maps, default 4096) keep only a coarse copy (at most nside
  2048, averaged from the full map) on the GPU, and the full-resolution tiles
  (512 x 512 texels) that are on screen are loaded on demand into a 256 MB
  atlas, found by the shader through a page table. Video memory use no longer
  depends on nside, so nside 8192 works on GPUs with little memory. Tiles are
  only loaded where a screen pixel covers less sky than a coarse texel, and
  load a few per frame, falling back to the coarse map until they arrive.
  Masks are shown at the coarse resolution while streaming.
- Pixels marked `UNSEEN` (and NaN/Inf) are drawn in a configurable color.
- Shaders are split into small files (`common`, `colormaps`, `healpix`,
  `projections`, `scale`, `masks`), assembled with an
  `#include` loader, and embedded in the binary as Qt resources.
- Shader compile and link errors are printed to the console.
- The map uploads to the GPU one face at a time, in parallel, and happens
  when a file is opened rather than the first time its tab is shown.

### Color
- 15 colormaps: grayscale, inferno, magma, plasma, viridis, cubehelix, jet,
  HSV, hot, cool, spring, summer, autumn, winter and rainbow.
- Custom colormaps from CSV (`r,g,b` or `#rrggbb` per line) or JSON (a name and
  a list of colors, optionally with positions) files. Load them from
  View > Custom Colormaps > Load Colormap..., or put them in the `colormaps/`
  folder of the app's config directory. They are stored as rows of a 256-entry
  lookup texture, appear after the built-in colormaps in the toolbar and in
  Settings, and work with `--colormap` (by name or file path). Up to 64.
- The default colormap is saved by name, so custom colormaps can be the
  default.
- Reverse colormap option.
- Adjustable color range (min/max) with a "Reset Range" button that restores
  the range of the data.
- Linear and logarithmic color scales. If the data range includes values <= 0,
  the log scale uses a log-style stretch so it stays defined.
- Configurable background color (outside the ellipse) and unseen-pixel color.

### Navigation
- Switching projection fades from the old picture to the new one (300 ms); it
  can be turned off in Settings > Appearance > Animation.
- Zoom (1x to 1000x, i.e. up to 100000%) and pan, always zooming toward the
  cursor.
- Interactive sky rotation: Ctrl + left-drag or middle-drag in any projection
  (plain left-drag in the Orthographic and Azimuthal views) grabs the sky
  point under the cursor and keeps it there. Double-click or Reset View
  restores the orientation. View > Set Rotation... has Center longitude /
  Center latitude / Roll boxes that apply live and can be typed into, and
  View > Reset Rotation restores the orientation. The cursor readout and
  graticule labels follow the rotation.
- Orientation (View > Orientation, Settings > Appearance, `--orientation`):
  Free shows the map in its own frame, and dragging also rolls the view like a
  trackball. Galactic, Ecliptic and Equatorial (J2000) show the sky in that
  frame, converted on the GPU from the map's `COORDSYS` keyword (Galactic when
  absent), with the graticule in that frame and its north pole kept up while
  dragging. Switching resets the rotation. The status bar shows the cursor in
  the displayed frame (l, b / λ, β / RA, Dec) along with RA / Dec, which now
  also respects the map's frame instead of assuming Galactic. The roll box in
  Set Rotation is disabled when the north is locked.
- Perspective: every projection can be drawn as the sky seen from the inside
  (longitude increasing to the left, the default) or from the outside like a
  globe (the mirror image). Switch it in View > Perspective, set the default in
  Settings > Appearance, or use `--view inside|outside`. The cursor readout,
  dragging, zoom to region, minimap and graticule labels follow it.
- Orthographic globe animation (Settings > Appearance, on by default): a drag
  that ends while the globe is still moving lets it keep spinning and slow down
  with friction (any click stops it), and Reset View, Reset Rotation and
  double-click glide back to the default orientation instead of jumping.
- Mouse wheel zoom, left-drag pan, double-click to reset the view.
- Touchpad support: pinch to zoom, two-finger scroll to pan, Ctrl+scroll to
  zoom, smart-zoom gesture to reset.
- Optional minimap (View > Minimap) in the bottom-right corner, shown only
  while zoomed in. A red box marks the visible region; click or drag inside
  it to recenter the view.
- The OpenGL viewport accounts for the display scale factor, so the anchor
  point stays under the cursor on scaled (HiDPI) screens.

### Region statistics
- Ctrl + Shift + drag (or View > Select Statistics Region) picks a rectangle
  in the current projection. The Statistics dock shows its pixel count, area,
  sky fraction, min, max, average, RMS and standard deviation, using the same
  validity and mask rules as the whole map. The region stays fixed on the sky
  and is outlined on the map; View > Clear Statistics Region removes it.
  The numbers are computed on a worker thread.
- The region can also be an ellipse, a polygon (click the corners; double
  click or Enter closes it, Esc cancels, right click removes the last corner)
  or a line (the great-circle arc between two dragged points, whose pixels are
  measured and whose length is shown instead of an area). View > Select
  Statistics Region is now a submenu with the four shapes.
- The histogram can plot the region next to the whole map (the "Region"
  option of the Statistics dock, remembered between sessions).

### Resolution
- Tools > Change Resolution lowers the nside of the current map and opens the
  result as a new tab. "Average the pixels" is healpy's ud_grade (optionally
  marking a pixel UNSEEN when any sub-pixel is). "Through the harmonics" does
  map2alm (iterated), drops the a_lm above the new resolution and runs
  alm2map, which filters out the power the new resolution cannot hold instead
  of aliasing it. Optionally the input map's pixel window function is divided
  out and the new nside's multiplied in; the windows are read from a FITS
  table (HEALPix's pixel_window_n*.fits), a .npy array or a text file.

### Derivatives and E/B maps
- Tools > Derivatives and E/B Maps computes, through the spherical harmonics,
  the Laplacian (each a_lm times -l(l+1)), the gradient magnitude |grad T|
  (from the theta and phi derivatives) or the E and B maps of the T, Q and U
  columns of the map's HDU (opened as two tabs). Results open as new tabs in
  the input's nside and ordering. Checked on known maps: the Laplacian of
  P2(cos theta) is -6 P2 and a pure E (B) input gives a B (E) map at 1e-8.
- The Laplacian multiplies small scales by l(l+1), so noise grows fast; the
  dialog notes it and the analysis l max can be lowered.

### Masks
- Masks > Add Mask From Map Column... lists the columns of the open maps' files
  (and of any other FITS or .npy file you add) so a mask stored next to the map,
  or in another file, can be picked without leaving the viewer. Maps that only
  exist in memory (results of operations) can be used too.
- Load one or more HEALPix mask files, and add more at any time.
- A Masks menu: Add Mask..., Clear All, and a submenu per mask with Enabled,
  Invert and Remove.
- Per-mask Invert inverts a mask (1 − m), for files that store 1 for
  "masked" instead of "keep". Like enabling, it only changes a uniform.
- Enabled masks are combined (product) on the GPU. Toggling a mask only
  changes a uniform and does not re-upload any data.
- Masks are stored as 8-bit values and packed four to an RGBA8 texture; up to
  16 masks can be loaded.
- "Hide" mode (Masks > Mode) paints masked pixels in the unseen color; "Dim"
  mode fades them with an adjustable strength (Masks > Dim Strength...).
- Masks must match the map's `nside`; a mismatch shows a warning and the file
  is skipped. A mask with a different pixel ordering is converted.
- The implicit color range ignores masked pixels while masks are enabled.
- Loading a map of a different size drops the loaded masks.

### Color bar
- Color Bar > Percentile Range... sets the color range between two percentiles
  of the valid, unmasked pixels (default 1% and 99%), so a few extreme pixels
  do not wash out the fluctuations.
- Optional color bar (View > Color Bar) with tick marks and labels. The tick
  count adapts to the width, and labels use a compact or scientific format.

### Power spectrum
- Compare > Cross-spectrum (TT) with... adds the cross-spectrum of the current
  map and another open map (same nside) as a curve. Independent noise averages
  out of it, so it is the null test of two splits. The current map's masks
  weight both maps, pixels unseen in either are left out, and the result is
  divided by the mean squared weight (not a full MASTER correction).
- Mask correction: the power spectrum dock can correct the spectra for the
  masks on the map (MASTER method, NaMaster's coupling coefficients), with
  C1 / C2 / Smooth apodization, bandpowers (Δℓ 4 to 64) shown at their
  effective multipoles, and the f_sky and the condition of the coupling matrix
  reported. TT, TE, EE, BB, TB and EB are corrected.
- E/B purification (Purify E, Purify B) removes the E to B leakage caused by
  the mask. Checked on simulations: a pure E sky gives BB bandpowers that are
  1e-6 of the standard ones' scatter.
- "Bin theory": the theory overlay can be convolved with the bandpower windows
  of the corrected spectrum.
- Fix: the README and the warning claimed the power spectrum used NaMaster; it
  used HEALPix's map2alm and ignored the masks. It now warns when a mask is
  applied but the correction is off.

### Projections and rotation
- Three more projections: Aitoff, Werner and Lambert azimuthal equal-area
  (`aitoff`, `werner`, `lambert_azimuthal` on the command line), 14 in all.
  Aitoff is the azimuthal equidistant map of the hemisphere with halved
  longitudes, so its inverse is exact; Werner is the heart-shaped equal-area
  map of the sphere (Bonne with the pole as standard parallel); Lambert
  azimuthal shows the whole sphere in a disk and rotates like the other disk
  projections. The stored projection numbers of the existing ones do not
  change.
- View > Rotation > Set Rotation... is a small window that stays open, has
  sliders as well as boxes and follows the rotation done with the mouse.
- View > Rotation > Center On: North Pole, South Pole, Equator.
- A right click recenters the view on the point under it, gliding along the
  great circle (View > Rotation > Recenter on Right Click, on by default). A
  frame keeps north up; in the free orientation Lock Roll When Recentering
  keeps the roll.

### Units and random maps
- Tools > Maps > Convert Units...: K, mK and uK as CMB (thermodynamic) or
  Rayleigh-Jeans temperatures, Jy/sr and MJy/sr, at a given frequency
  (`include/Units.hpp`). The source unit is read from the column's FITS
  `TUNIT`; the converted map remembers its unit.
- The theory curve of the power spectrum is scaled to the unit in the `TUNIT`
  of the column being analysed (when it is a CMB temperature). The Settings >
  Theory map unit is now the default for files that give none.
- Tools > Maps > Generate Random Map...: Gaussian or uniform noise (seeded per
  block of pixels, so the same seed gives the same map on any number of
  threads), or a CMB realization from the theory spectrum (temperature, or
  T, Q and U) with an optional Gaussian beam, from nside 1 to 8192.

### Plot export
- The power spectrum and the histogram export to SVG and PDF as well as PNG.
  SVG and PDF are vector graphics drawn again from the plot's data (axes,
  ticks, grid, curves, legend) with a QPainter (`include/PlotRenderer.hpp`),
  because the Qt Graphs view can only be grabbed as pixels. They show the
  current zoom, scales and compared curves. Needs Qt Svg.
- Settings > Appearance: "Keep the plot colors in SVG / PDF export" (on by
  default). When off, the export is black on white with the curve colors
  darkened for paper.

### Interface
- Menus are grouped by topic: a new Colormap menu (custom colormaps, reverse,
  color bar), View > Zoom, Rotation, Colors and Statistics Region submenus,
  Tools > Maps (the operations) and Tools > Analysis, with separators between
  the groups, "..." on the items that open a dialog (File > Export Image...)
  and icons on the common items (from the icon theme, with Qt's own icons as
  a fallback).
- Key bindings are tied to a `Command` enumerator (`include/Command.hpp`)
  with a fixed stored name each, not to the menu path, so moving or
  relabelling a menu item no longer loses the key a user set. The stored
  names are the ones the old menu paths gave, so existing keys keep working.
- `--export` (`-e`) is now `--output` (`-o`). `-o` used to be the short flag of
  `--orientation`, which now has only its long form.
- The colormap options of the command line have a `c` prefix, to show they are
  for the colormap: `--creverse`, `--cscale`, `--cmin` and `--cmax` (were
  `--reverse`, `--scale`, `--min` and `--max`), and `-r` and `-s` are removed.
  `--cscale` now accepts `asinh`, as its help said.
- Help > Usage (`F1`) opens the usage guide (`docs/USAGE.md`, embedded in the
  program): a section list, search that filters the sections, and the text on
  the right. It covers every menu, dock, tool and setting, the shortcuts, the
  command line, limits and a glossary.
- Help > About and the About page of the settings show the same text
  (`include/AboutInfo.hpp`) under an animated banner: a slowly turning conical
  rainbow behind the name (in the Major Mono Display font). The animation only
  runs while it is visible.
- The About dialog has three tabs: About, Libraries (the code libraries hpvis
  uses, with links) and License (the AGPL-3.0 text, embedded from
  the new `LICENSE` file).
- Sessions: the files open when the window closes (with their HDU / array and
  column / row, and which tab was current) are reopened at the next start,
  in the same order, when no file is given on the command line. Files that no
  longer exist are skipped with a note in the status bar. Settings > Files >
  "Reopen the files that were open when the program was closed" turns it off;
  File > Reopen Last Session does it on demand.
- Fix: starting hpvis without a file on the command line no longer throws.
- File explorer: a dock on the left (View > File Explorer) lists the folders and
  the map files (FITS, `.npy`, `.npz`) under a root folder, with a path bar, a
  parent-folder button and a "Show all files" option. Double-click or Enter
  opens a file in a new tab (or switches to its tab if it is already open);
  the right-click menu can set a folder as the root, open the containing
  folder and copy a path. The explorer follows the current tab.
- Drag and drop: map files dragged onto the window from the explorer or from a
  file manager open in new tabs; a dropped folder becomes the explorer's root.
- Custom keyboard shortcuts: Settings > Shortcuts lists every menu command and
  the viewer's region keys (finish polygon, cancel selection) and lets you bind
  any key or key chord to them. Binding a key that another command already
  uses takes it from that command, and says which one lost it.
- View > Zoom > Zoom In / Zoom Out and View > Pan > Left / Right / Up / Down
  commands, with no key by default, to bind in Settings > Shortcuts.
- Tabbed interface: open several maps at once, each with its own view and
  settings.
- A toolbar with the frequently used controls: HDU, Column, Projection,
  Orientation and Colormap. Everything else is in the menus: View (pixel ordering, colors,
  color scale, reverse colormap, color bar range, graticule, rotation), Masks
  and Tools.
- Toolbar and menu controls follow the current tab when you switch tabs.
- Clicking the map takes keyboard focus from the toolbar, so the shortcuts
  keep working.
- Statistics and Power Spectrum are dockable panels (Tools > Analysis): dock
  them to any edge, float them, or close them, and the layout is remembered.
  They follow the current tab. The power spectrum keeps a result per map and
  only recomputes when you press Compute / Recompute. While it runs the dock
  shows a progress bar with the current step and the elapsed time, and the
  button becomes Cancel (it stops after the current transform), and warns when the map's
  HDU, column or masks changed since.
- The power spectrum dock has Accuracy (Fast 0, Normal 1 or Accurate 3
  refinement rounds) and lmax (2 x nside, 3 x nside - 1 or nside) choices,
  remembered between runs. Fewer rounds and a lower lmax are much faster, and
  the dock shows what the current result used. The defaults are Normal and
  2 x nside.
- The power spectrum plot has a choice of y quantity (Dℓ, Cℓ or ℓ²Cℓ) and
  logarithmic ℓ and y axes (both remembered), a hover readout of ℓ and the
  value at the nearest point, wheel zoom around the cursor (Shift: ℓ only,
  Ctrl: y only), drag to pan and double-click to show everything. The Export
  menu saves the plot as a PNG image or all computed spectra (Cℓ and Dℓ for
  ℓ = 0..lmax, with nside, lmax and the refinement rounds in a header line) as
  CSV. The plot's background, foreground (text and axes) and line colors can
  be picked in the dock or in Settings > Appearance, and are remembered.
- Tools > Operate on Maps... combines maps pixel by pixel into a new map.
  Inputs are open maps and/or FITS files (each with its own HDU and column),
  named A, B, C, ...; the operation is a preset (add, subtract, multiply,
  divide, mean, absolute difference, maximum, minimum) or any expression such
  as `(A - B) / sqrt(C)` with + - * / ^, parentheses, abs, sqrt, log, log10,
  exp, sin, cos, tan, min, max, pow and pi. Maps with different nsides are
  brought to the highest, lowest or first nside, and orderings are matched.
  Unseen pixels, divisions by zero and other undefined values stay unseen in
  the result. The result opens as a new tab that works like any other map
  (statistics, power spectrum, masks, export), and File > Save Map As...
  writes any map, including a computed one, to a FITS file.
- The power spectrum dock can compare spectra. Its Compare menu overlays the
  spectra of other open maps (once computed there) and curves loaded from text
  files, such as a theory spectrum; the files have l in the first column and
  one column per spectrum (header names TT, EE, BB, TE, TB, EB, or C_l_TT /
  D_l_TT as in the CSV export; without a header the second column is TT), with
  values as C_l or D_l (asked). The plot gets a legend and the hover readout
  lists every curve at that multipole. The mode picks Overlay, Ratio to this
  map or Difference from this map, and all of it follows the chosen spectrum,
  y quantity and axis scales.
  "Common ℓ range" limits all curves to the highest multipole they all
  have (maps of different nside end at different multipoles). The CSV export
  includes the compared maps and curves too: their columns end in `@name`,
  and are empty where a curve has no value.
- Tools > Analysis > Statistics shows nside, npix, minimum, maximum, average,
  RMS, standard deviation and the sky fraction (f_sky). The statistics are
  computed once on load and whenever masks change, so switching tabs with
  large maps stays fast. They only include pixels kept by the enabled masks.
- The Statistics dock has a pixel value histogram of the current map. Choose
  the field (column) of the map, the number of bins, density or counts, a log
  y axis, whether the enabled masks are used, and whether to clip the outliers
  (0.1 % to 99.9 %). Compare overlays the histograms of other open maps on the
  same bins (the union of their ranges), or shows them as a ratio to, or a
  difference from, the current map. The plot has a legend, a hover readout of
  the bin and every curve's value, wheel zoom, drag pan and double-click to
  reset, uses the plot colors of the power spectrum plot, and can be exported
  as an image or as CSV (bins, counts and density of every curve). Fields are
  read from the file, so a 0 / 1 map shows its zeros; a computed map uses its
  values in memory.
- View menu toggles for the minimap and the color bar.
- Full-width status bar showing the file name, file size, zoom level, and the
  cursor's longitude/latitude, pixel index and pixel value.
- File > Open Recent lists the last 10 opened files (newest first, with a
  "Clear Recent Files" entry). The list is saved in
  `recent_files.txt` in the app data directory
  (`~/.local/share/hpvis/` on Linux).
- Open files from the File menu, or from the command line (`hpvis
  file.fits ...`). Command-line options override the saved defaults: `--hdu`,
  `--column`, `--colormap`, `--reverse`, `--scale`, `--min`, `--max`,
  `--projection`, `--graticule`, `--pixel-grid` and `--mask`. `--output FILE` saves the view as
  an image and exits, and `--info` / `--stats` print the HDUs and columns or
  the map statistics without opening a window.
- Files are opened with `fitshandle`: every HDU that holds a HEALPix map (NSIDE and
  ORDERING keywords, columns of 12*nside^2 values) is listed in the toolbar (HDU and Column), and switching either one
  reloads that map in the background. The first map HDU / column is used
  when a file is opened.
- File > FITS Header... opens a dialog with the FITS header cards
  (keyword, value, comment) of any HDU in the current file, with a filter box
  and a Copy button.
- Settings dialog (Tools > Settings) with General, Appearance, Overlays and
  About pages, grouped into sections, and a search box. It stores, with
  `QSettings`:
  - General: the number of recent files, whether file dialogs start in the
    last used folder, and toolbar / status bar visibility.
  - Appearance: the default projection, colormap, reverse, scale, background
    and unseen colors, and the orthographic shadow and limb darkening.
  - Overlays: color bar, minimap, graticule (visibility, spacing, color) and
    the default mask mode and dim strength.

  Changes also apply to maps that are already open.
- Maps and masks are read on background threads, so the window stays
  responsive while large files load (the status bar shows "Loading...").
  Several files opened together load in parallel.
- Map statistics (range, f_sky, average, RMS, standard deviation) and the mask
  weight conversion run on all CPU cores.
- Error dialog when a map cannot be loaded, including HEALPix library errors.
- Export Image opens a dialog first, asking for an optional title (drawn above
  the map), the format (PNG, JPEG, BMP), the width in device pixels, the JPEG
  quality and whether to keep a transparent background; the file name gets the
  extension of the chosen format when none is typed.

### Internals
- One `UNSEEN` constant and an `isSeen()` test (`include/Unseen.hpp`) replace
  the hardcoded -1.6375e30 / -1e30 values and the four copies of the validity
  check. Pixels count as unseen below half of UNSEEN; the shader keeps an
  equivalent cutoff.
- Per-pixel loops of the smoothing, resolution, power spectrum and `--stats`
  code run on all cores, and the mask-corrected spectrum no longer copies the
  weights and the T / Q / U maps before weighting them.
- Fix: smoothing crashed instead of reporting an error when the map had no Q
  and U columns (HEALPix's PlanckError is not a std::exception).

### Build and packaging
- A man page is written in `docs/MAN.md` and converted with pandoc during the
  build; it is installed to `share/man/man1` when pandoc is found.
- The man page was brought up to date (`--version`, `--pixel-grid`, the `asinh`
  scale, `.npz` files, the files hpvis uses, more examples) and its footer now
  shows the project version from CMake.
- `INSTALLATION.md` lists the dependencies (CFITSIO, autotools, GSL, FFTW3,
  CBLAS, ...) with package commands for Arch, Debian/Ubuntu and Fedora, and
  the build and install steps.
- `cmake --install` installs the vendored HEALPix, libsharp and libnmt shared
  libraries to `lib/hpvis` and sets the binary's RPATH to find them. The
  bundled cfitsio is no longer built or installed, so it cannot overwrite the
  system library.
- CMake build with Qt 6, vendored cfitsio, and OpenMP linked. HEALPix C++ and
  libsharp are built from the vendored sources into the build tree, so no
  prebuilt libraries or absolute paths are kept in the repository. They are
  built with `-O3` to speed up the spherical harmonic transforms.
- The project is named `hpvis`.
- Sample data in `samples/` (WMAP nside 32, Planck dust nside 2048, and two
  test masks).
