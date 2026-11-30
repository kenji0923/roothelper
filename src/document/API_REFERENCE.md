# API Reference Guide - roothelper

Welcome to the `roothelper` C++ API reference manual. This library provides helper classes and utilities to simplify plotting, formatting, and saving CERN ROOT object data.

All classes and functions are located inside the `roothelper` namespace.

---

## 1. Analysis Submodule (`analysis.h`)

Provides arithmetic and layout conversion utilities for histograms and graphs.

### Functions

```cpp
TH1* ScaleHistoX(TH1* h, double scale);
```
* **Purpose**: Scales all X-axis bin edges of a histogram by a constant factor and returns a new histogram. Useful for unit conversions (e.g., seconds to milliseconds).
* **Parameters**:
  * `h`: Pointer to the input histogram.
  * `scale`: Scaling factor.
* **Returns**: Pointer to the newly created scaled histogram (caller takes ownership).

```cpp
TH1* ConvertToDensityHisto(TH1* h);
```
* **Purpose**: Divides each bin content and its error by the bin width to convert the histogram into a density plot. Useful for comparing plots with variable/non-uniform binning.
* **Parameters**:
  * `h`: Pointer to the input histogram.
  * **Returns**: Pointer to the density histogram (caller takes ownership).

```cpp
TGraphErrors* GetGraphG0xAPlusG1(double a, const TGraphErrors* g0, const TGraphErrors* g1);
```
* **Purpose**: Computes the linear combination `Y_new = a * Y_0 + Y_1` point-by-point, propagating the errors on the Y-values. Assumes `g0` and `g1` share identical X coordinates.
* **Parameters**:
  * `a`: Scaling factor for the first graph's Y values.
  * `g0`: First input graph.
  * `g1`: Second input graph.
  * **Returns**: Pointer to the combined `TGraphErrors` (caller takes ownership).

---

## 2. Container Submodule (`container.h`)

Provides classes to load lists of keys from ROOT files, wrap them in polymorphic interfaces, and plot them in groups.

### `ObjectList`

Helper class to load lists of objects dynamically from a `TDirectory`.

```cpp
explicit ObjectList(const std::string& list_name);
```
* **Purpose**: Construct an `ObjectList` with a given name.

```cpp
template <class ObjectType>
int LoadData(TDirectory* directory, const std::vector<std::string>& path_list, const std::vector<std::string>& title_list = {});
```
* **Purpose**: Load objects from a directory using a vector of relative paths, optionally overriding titles. Returns the number of loaded objects.

```cpp
int GetListSize() const;
const std::vector<TObject*>& GetObjectList() const;
```
* **Purpose**: Retrieve the size or raw list of loaded `TObject` pointers.

---

### `IContainerWrapper` & `ContainerWrapper`

`IContainerWrapper` is an abstract interface wrapper that represents ROOT container objects (`TMultiGraph` or `THStack`). `ContainerWrapper` is its templated implementation.

```cpp
template <class ContainerType>
struct ContainerWrapper : IContainerWrapper;
```
* **Usage**: Typically instantiated as `ContainerWrapper<TMultiGraph>` or `ContainerWrapper<THStack>`. It automatically assigns matching color rings and styles as child objects are added to the container.

---

### `MultiObject`

High-level wrapper that groups multiple graphs or histograms and handles drawing them as a single object.

```cpp
MultiObject(MultiObjectType object_type, const std::string& nametitle, TDirectory* directory, const std::vector<std::string>& object_name, const std::string& add_option = "");
```
* **Purpose**: Loads the list of files from `directory` and initializes a `TMultiGraph` or `THStack`.

```cpp
void Draw(std::string option = "");
```
* **Purpose**: Draws the combined object to the active pad.

---

## 3. DataSaver Submodule (`data_saver.h`)

Coordinates plotting canvas images to disk and saving native C++ objects in a structured `.root` file.

### `DataSaver`

```cpp
explicit DataSaver(const std::filesystem::path& base_directory, bool is_recreate = false);
```
* **Purpose**: Creates the base output directory and opens the output file `data.root`.

```cpp
void WriteCanvas(TCanvas* c, const std::filesystem::path& relative_save_directory = "") const;
```
* **Purpose**: 
  1. Prints the canvas to disk as `PDF` and `PNG`.
  2. Recursively calls `SaveObject` to write the canvas and its contents into `data.root`.

### Subdirectory Storage Structure
To prevent cluttering, child objects drawn inside canvases or container variables are automatically saved in separate, nested directories:
* **TCanvas** `c_xxx` -> Children saved in `data_c_xxx/`
* **TMultiGraph** `mg_xxx` -> Children saved in `data_mg_xxx/`
* **THStack** `hs_xxx` -> Children saved in `data_hs_xxx/`

---

## 4. Graphics Submodule (`graphics.h`)

Manages layout dimensions, canvas formatting, and dynamic margin optimization.

### Styling & Axis Solvers

```cpp
void Prepare();
```
* **Purpose**: Sets up global styles, custom color schemes, and font configurations.

```cpp
TCanvas* CreateCanvas(const std::string& name, const std::string& title, unsigned int n_pad_x = 1, unsigned int n_pad_y = 1, ...);
```
* **Purpose**: Creates a customized canvas divided into grid coordinates.

```cpp
TCanvas* CreateTwoColumnCanvas(const std::string& name, const std::string& title);
```
* **Purpose**: Creates a 1400×500 canvas with one drawing pad for a figure spanning two
  publication columns. It does not divide the canvas or change `GraphicsSize::current`.
* **Layout**: `SetAxes` adapts to the active pad's aspect ratio, including canvases created
  with `CreateCanvas(..., 1, 1, 1400, 500)`. On this wide pad, the preset right margin,
  content-based left margin, horizontal margin increments, Y-label offsets, Y/Z-title spacing and palette widths use
  half their standard horizontal fraction. Text sizes and vertical margins stay the same.
  Numeric labels and exponents can still require extra space.
* **Scope**: The scale is `min(1, reference_aspect / pad_aspect)`, available through
  `GetHorizontalMarginScale()`. A two-pad 1400×500 grid still has ordinary 700×500 pads.
  Uniform resizing keeps the scale; restyle with `SetAxes` after changing the aspect.
  The left margin is recomputed from label/title space with no preset minimum, so short
  labels do not inherit an oversized margin. Repeated styling and resizing discard the
  previous left margin. `GraphicsSize::left_margin` remains for source compatibility but
  is not used by `SetYAxis`/`SetAxes`. Apply manual overrides after `SetAxes`.

```cpp
roothelper::Prepare();
auto* canvas = roothelper::CreateTwoColumnCanvas("spectrum", "Spectrum");
graph->Draw("AL");
roothelper::SetAxes(graph);
roothelper::PutLegend();
canvas->Print("spectrum.pdf");
```

For equal printed text size, place the wide figure at twice the width of a normal 700×500
figure (for example, 172 mm versus 86 mm).

A second Y scale can show another quantity against the same horizontal coordinates.
Draw the primary frame first, then supply the secondary range in its own units.
Map the plotted secondary data onto the primary frame separately.

```cpp
roothelper::SetAxes(frame);
auto* power = roothelper::DrawRightYAxis(0.0, 2.5, "Laser power (mW)");
power->SetLabelColor(kBlue);
power->SetTitleColor(kBlue);
power->SetLineColor(kBlue);
```

The fourth argument selects logarithmic labels on the secondary scale, independently
of the primary pad's log settings. The wrapper places inward ticks at the right edge
of the frame. With a titled primary Y axis, it measures both sets of tick labels and
the thickness of both rotated titles, matching the left-side label-to-title gap
and the space between the title and the outer pad edge. An untitled primary
axis uses the compact default spacing. A subsequent `SetAxes(frame)` refreshes the axis after a range change or
canvas resize. Repeating `DrawRightYAxis` updates the same pad-owned `TGaxis`.
Ranges must be finite and increasing, with a positive minimum for logarithmic
labels. Invalid ranges return `nullptr`.

For stacked panels, format each panel first, then assign both the larger of the
two left margins and the larger of the two right margins. This aligns their
frames while retaining room for the secondary scale.


```cpp
void SetAxes(GraphType* graph_object, Option_t* draw_option = "");
```
* **Purpose**: High-level routine that styles the X, Y, and Z axes on a graph/histogram and calls layout optimizations.
* **Compiled instantiations**: `SetXAxis`, `SetYAxis`, `SetZAxis` and `SetAxes` are compiled into
  the library for the types in `ROOTHELPER_FOR_EACH_AXIS_TYPE` (TGraph, TGraphErrors,
  TGraphAsymmErrors, TH1, TH1F, TH1D, TH1I, TH2, TH2F, TH2D, TH2I, TProfile, TMultiGraph,
  THStack, TGraph2D) and declared `extern template`, so callers and the ROOT interpreter use
  them without instantiating. Other types are instantiated as usual.

`SetXAxis` uses a label offset of `-0.010` on log-X pads to reduce the label gap;
linear X axes use the X offset from `gStyle`. `SetYAxis` uses the Y offset from
`gStyle` (ROOT default: `0.005`), multiplied by the horizontal scale on wide pads.
For log Y, `GetYAxisLabelOffset` cancels ROOT's extra width-relative gap so that
the rendered digits remain as close to the axis as on a linear pad. Set the pad's
log flags before styling; restyle after
changing them. This is not a repaint callback. See
[usage and verification commands](../../doc/command.html).

```cpp
void OptimizeYAxisLayout(TAxis* y_axis, double extra_label_shift = 0.0);
```
* **Purpose**: Solves the Y-axis label width dynamically and applies a constant-gap offset formula:
  `title_offset = (distance_from_axis / title_size) * 0.60 + 0.20 * horizontal_scale`.
  Tick/gap distances and the minimum offset are scaled horizontally; measured label
  widths are already in active-pad NDC. This keeps title spacing consistent on wide pads.
  `extra_label_shift` (NDC) adds to the distance when the labels were moved away from the axis.

```cpp
void AdjustAxisLabelSpace(TAxis* x_axis, TAxis* y_axis);
```
* **Purpose**: Called by `SetYAxis` (and so `SetAxes`). Widens the right margin when the
  last X label would be clipped at the pad edge. When the first X label and the lowest Y
  label overlap at the bottom-left corner, moves only the first X number down and the
  lowest Y number left by the same minimal pixel distance (rounded up to one pixel).
  For log labels, the base and superscript are checked separately so their blank
  space does not cause excess movement. All other labels, titles, and the bottom
  margin stay in place. The correction uses
  native ROOT label formatting and survives saving/reopening a ROOT file. It is
  recalculated by `SetAxes` after a range or size change. Explicit custom text or
  nonstandard label geometry is left untouched; automatic horizontal alignment from
  older saved figures is cleared.
  When TGaxis draws an exponent
  factor (`x10^{n}`, same decision rule as TGaxis including `SetMaxDigits` and
  `gStyle->SetExponentOffset`), widens the right margin for the X factor right of the axis
  end and sets the top margin for the Y factor above the axis (replacing the former fixed
  0.085). Label positions follow TGaxis geometry for linear and log axes (font 42).
  Log Y adds a quarter text height of label/title clearance by shifting the frame
  and labels right, with a compensating title offset that keeps the title in place.

Color-bar titles have an additional `0.10 * horizontal_scale` title offset to give the
Z labels similar clearance to Y labels. Their right margin reserves the palette, measured
labels and title without the former extra 1% outer buffer. Wide pads preserve the same
pixel spacing as ordinary pads.

### Legend placement

```cpp
TLegend* PutLegend(Option_t* option = "", double margin = kLegendMargin, LegendBox* placement = nullptr);
TLegend* PutLegend(LegendPosition leg_pos, Option_t* option = "", double width = 0.0, double height = 0.0, LegendBox* placement = nullptr);
TLegend* PlaceLegend(TLegend* leg, double margin = kLegendMargin, double text_size = ..., LegendBox* placement = nullptr, bool allow_shift = true);
TLegend* PlaceLegend(TLegend* leg, LegendPosition corner, double margin = kLegendMargin, double text_size = ..., LegendBox* placement = nullptr, bool allow_shift = true);
LegendBox FindLegendBox(double width, double height, double margin = kLegendMargin, const TObject* ignore = nullptr, bool allow_shift = true);
LegendBox GetMaxLegendBox(LegendPosition corner, double margin = kLegendMargin, const TObject* ignore = nullptr, bool allow_shift = false);
LegendBox FindMaxLegendBox(double margin = kLegendMargin, const TObject* ignore = nullptr, bool allow_shift = false);
std::pair<double, double> GetLegendContentSize(TLegend* leg, double text_size);
```
* **Occupancy**: all primitives of the active pad are rasterized, including objects drawn
  with `SAME`, members of `TMultiGraph`/`THStack`, fit functions, lines, boxes, markers,
  texts and panes (`TPaveText`, other legends). Empty frame histograms are ignored.
* **Margin**: `kLegendMargin = 0.02` of the pad height, kept from the frame and from every
  drawn object; the horizontal gap has the same physical length.
* **`LegendBox`**: corner (`position`), NDC coordinates `x1, y1, x2, y2`, `shift` (NDC distance
  moved from the corner along the vertical frame edge; 0 at the corner, `IsShifted()`) and
  `text_scale` (1 unless the text had to be reduced).
* **`GetMaxLegendBox` / `FindMaxLegendBox`**: largest-area free box at a corner / at the best
  corner. With `allow_shift`, boxes moved down from top corners or up from bottom corners are
  also considered and the coordinates show where the box is.
* **Placement order** (`PutLegend()`, `PlaceLegend`, `FindLegendBox`): the legend is sized to its
  content at the target text size, never enlarged.
  1. A corner where it fits; the one with the most free area.
  2. If no corner fits (e.g. lines along both the top and the bottom), the smallest move from
     a corner along the frame edge (top corners down, bottom corners up) at which it fits.
  3. Only if it fits nowhere, the text is reduced by the smallest factor, over all corners and
     moves.
  Pass `allow_shift = false` to skip step 2. `placement` receives the result.
* **`PutLegend(corner)`**: same sizing restricted to one corner (moving along its edge is
  allowed). Giving `width` and `height` (> 0) keeps the former fixed-size behavior.

---

## 5. Utility Scripts (`script/`)

The repository includes helper scripts to streamline the development cycle and integrate WSL with Windows environments.

### `rooti` (Python Wrapper for Macro Runs)
A CLI script that automates type inference and formatting for ROOT macro parameters.
* **Usage**: `rooti [-nb] [-nq] <script.cpp> [macro_args...]`
* **Features**:
  * Automatically detects and formats booleans (`true`/`false`), numeric types, braced initializer lists (e.g. `{1.0, 2.0}`), and strings (wrapping them in quotes and escaping internal quotes).
  * Executes the command using `root -b -q 'script.cpp(args)'` by default.
  * `-nb`: Do not suppress batch mode (runs without `-b`).
  * `-nq`: Do not quit after macro execution (runs without `-q`).

### `CreateRootClangd` (Language Server Protocol Setup)
A bash helper to configure `.clangd` local compiler flags for code intelligence.
* **Usage**: Run `./CreateRootClangd` in the project root directory.
* **Features**:
  * Creates a local `.clangd` file if it does not exist.
  * Retrieves compile flags from `root-config --cflags` and adds them to `.clangd`, allowing modern language servers (e.g. clangd) to correctly parse ROOT headers and symbols.

### `open_root_browser.bat` (Windows-WSL File Association)
A Windows Batch file mapping local files to the WSL environment.
* **Usage**: Associate `.root` files in Windows Explorer to open using this batch script.
* **Features**:
  * Automatically translates UNC and local paths using `WSLENV` path translation flags (`/p`).
  * Launches the interactive `TBrowser` via WSLg using `wsl bash -lc "root -l \"$ROOT_FILE_PATH\" -e \"new TBrowser\""`.
