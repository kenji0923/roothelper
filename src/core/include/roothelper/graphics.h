#ifndef ROOTHELPER_GRAPHICS_H_
#define ROOTHELPER_GRAPHICS_H_

#include <TAxis.h>
#include <TCanvas.h>
#include <TCollection.h>
#include <TGaxis.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TH1.h>
#include <TH2.h>
#include <TH2D.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TLine.h>
#include <TMultiGraph.h>
#include <TPad.h>
#include <TPaletteAxis.h>
#include <TStyle.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

class TGraphErrors;
class TGraphAsymmErrors;
class THStack;
class TH1I;
class TH2I;
class TProfile;

namespace roothelper {

// Tighten log-X labels. Log-Y needs a separate, width-aware correction.
inline constexpr double kLogAxisLabelOffset = -0.010;

class IContainerWrapper;

/**
 * @struct GraphicsSize
 * @brief Layout tokens and configuration for padding, margins, and sizes in the pad/canvas.
 */
struct GraphicsSize {
  static GraphicsSize current;

  unsigned int pad_pixel_w;
  unsigned int pad_pixel_h;
  double text_size;
  double title_offset_x;
  double title_offset_y;
  double title_offset_step_horizontal;
  double top_margin;
  double right_margin;
  double bottom_margin;
  double left_margin;  // Legacy preset value; SetYAxis derives its margin from the labels/title.
  double top_margin_with_exponent;
  double right_margin_with_exponent;
  double right_margin_with_palette;
  double margin_step_horizontal;
  double margin_step_vertcical;
};

inline const GraphicsSize kGraphicsSize8pt = {
    700, 500, 0.05195, 1.1, 1.15, 0.225, 0.03, 0.005, 0.14, 0.14, 0.06, 0.07, 0.18, 0.019, 0.01,
};

inline const GraphicsSize kGraphicsSize10pt = {
    700, 500, 0.06494, 1.15, 1.20, 0.2, 0.01, 0.005, 0.155, 0.15, 0.06, 0.07, 0.20, 0.025, 0.01,
};

// Nominal 11 pt at the same publication scale as the 8 pt preset.
inline const GraphicsSize kGraphicsSize11pt = {
    700,    500,   0.05195 * 11.0 / 8.0, 1.1, 1.20, 0.2, 0.03, 0.005, 0.18, 0.18, 0.085, 0.07, 0.22,
    0.0275, 0.011,
};

inline const GraphicsSize g_size_8pt = kGraphicsSize8pt;
inline const GraphicsSize g_size_10pt = kGraphicsSize10pt;
inline const GraphicsSize g_size_11pt = kGraphicsSize11pt;

/**
 * @brief Initialize global style, font settings, and layout parameters for ROOT.
 */
void Prepare();

/**
 * @brief Helper to get default pad columns and rows based on total plot count.
 */
std::pair<unsigned int, unsigned int> GetDefaultNPad(unsigned int n_plot);

/**
 * @brief Create a TCanvas partitioned into sub-pads.
 *
 * @param name Canvas name.
 * @param title Canvas title.
 * @param n_pad_x Sub-pad count horizontally.
 * @param n_pad_y Sub-pad count vertically.
 * @param each_size_x Width of a single pad in pixels.
 * @param each_size_y Height of a single pad in pixels.
 * @return TCanvas* Pointer to the created TCanvas.
 */
TCanvas* CreateCanvas(const std::string& name, const std::string& title, unsigned int n_pad_x = 1,
                      unsigned int n_pad_y = 1,
                      unsigned int each_size_x = GraphicsSize::current.pad_pixel_w,
                      unsigned int each_size_y = GraphicsSize::current.pad_pixel_h);

/**
 * @brief Create a 1400 x 500 canvas with one pad for a figure spanning two columns.
 *
 * SetAxes adapts horizontal layout to the active pad; this does not change
 * GraphicsSize::current or the layout of other canvases.
 */
TCanvas* CreateTwoColumnCanvas(const std::string& name, const std::string& title);

/**
 * @brief Horizontal layout scale for a pad wider than the GraphicsSize reference aspect.
 *
 * Returns 0.5 for a 1400 x 500 pad with the standard 700 x 500 reference, and 1
 * for reference-aspect or narrower pads. Uniform resizing preserves the scale.
 * Text sizes and vertical margins are unchanged.
 */
double GetHorizontalMarginScale();

/**
 * @brief Create a TCanvas with an automatically determined pad grid.
 */
TCanvas* CreateCanvasWithDefaultPadMatrix(
    const std::string& name, const std::string& title, unsigned int n_pad = 1,
    unsigned int each_size_x = GraphicsSize::current.pad_pixel_h,
    unsigned int each_size_y = GraphicsSize::current.pad_pixel_h);

/**
 * @brief Retrieve a color from the predefined cyclic color ring.
 */
Color_t GetColorInRing(unsigned int index);

/**
 * @brief Increase the active pad's top margin.
 */
double IncreaseTopMargin(double scale = 1.0);

/**
 * @brief Increase the active pad's right margin.
 */
double IncreaseRightMargin(double scale = 1.0);

/**
 * @brief Increase the active pad's left margin and adjust Y-axis title offset accordingly.
 */
template <class GraphType>
double IncreaseLeftMargin(GraphType* graph_object, double scale = 1.0) {
  const double current = gPad->GetLeftMargin();
  const double next = std::max(0.0, current + scale * GraphicsSize::current.margin_step_horizontal *
                                             GetHorizontalMarginScale());

  gPad->SetLeftMargin(next);
  graph_object->GetYaxis()->SetTitleOffset(graph_object->GetYaxis()->GetTitleOffset() +
                                           scale *
                                               GraphicsSize::current.title_offset_step_horizontal *
                                               GetHorizontalMarginScale());

  return next;
}

enum class LegendPosition { TopLeft, TopRight, BottomRight, BottomLeft };

// Default gap between a legend and the frame or drawn objects, as a fraction of the pad
// height. The horizontal gap has the same physical length.
inline constexpr double kLegendMargin = 0.02;

/**
 * @struct LegendBox
 * @brief Legend rectangle in pad NDC, anchored at a frame corner.
 *
 * A box may be moved away from its corner along the vertical frame edge (top corners move
 * down, bottom corners move up) when no corner has room; `shift` gives the distance.
 */
struct LegendBox {
  LegendPosition position = LegendPosition::TopRight;
  double x1 = 0.0;
  double y1 = 0.0;
  double x2 = 0.0;
  double y2 = 0.0;
  // Distance moved from the corner, in NDC (pad-height fraction); 0 at the corner.
  double shift = 0.0;
  // Factor applied to the text size (and the box) to fit; 1 when nothing was reduced.
  double text_scale = 1.0;

  double Width() const { return x2 - x1; }
  double Height() const { return y2 - y1; }
  bool IsEmpty() const { return Width() <= 0.0 || Height() <= 0.0; }
  bool IsShifted() const { return shift > 0.0; }
};

/**
 * @brief Find the largest free rectangle anchored at a frame corner of the active pad.
 *
 * Every object drawn on the pad (including those drawn with "SAME") is rasterized: graphs,
 * multigraphs, stacks, histograms, functions, lines, boxes, markers, texts and panes. The box
 * keeps `margin` from the frame and from the drawn objects. Area is measured in pixels.
 *
 * @param corner Frame corner the box starts from.
 * @param margin Gap as a fraction of the pad height.
 * @param ignore Object excluded from the occupancy (e.g. the legend being placed).
 * @param allow_shift Also consider boxes moved along the vertical frame edge (down from a top
 *        corner, up from a bottom corner); the result reports the coordinates and shift.
 * @return LegendBox Empty box if no free space is found.
 */
LegendBox GetMaxLegendBox(LegendPosition corner, double margin = kLegendMargin,
                          const TObject* ignore = nullptr, bool allow_shift = false);

/**
 * @brief Find the corner whose free rectangle is the largest.
 */
LegendBox FindMaxLegendBox(double margin = kLegendMargin, const TObject* ignore = nullptr,
                           bool allow_shift = false);

/**
 * @brief Find where a box of a given size (NDC) is placed.
 *
 * A corner where the box fits is preferred (most free area first). Otherwise, with
 * `allow_shift`, the smallest shift from a corner at which it fits is used. If it fits
 * nowhere, the box is reduced as little as possible (text_scale < 1), over all corners and
 * shifts.
 */
LegendBox FindLegendBox(double width, double height, double margin = kLegendMargin,
                        const TObject* ignore = nullptr, bool allow_shift = true);
LegendBox FindLegendBox(LegendPosition corner, double width, double height,
                        double margin = kLegendMargin, const TObject* ignore = nullptr,
                        bool allow_shift = true);

/**
 * @brief Measure the size that a legend needs at a given text size.
 *
 * @return std::pair<double, double> Width and height in pad NDC.
 */
std::pair<double, double> GetLegendContentSize(TLegend* leg, double text_size);

/**
 * @brief Size and place a legend so that it does not overlap drawn objects.
 *
 * The legend is shrunk to its content at `text_size`, then placed as by FindLegendBox: at the
 * corner with the most free area where it fits, else moved along the frame edge from a
 * corner (top corners down, bottom corners up) by the smallest distance that fits, else with
 * the text reduced just enough. The legend itself is ignored when measuring occupancy.
 *
 * @param leg Legend to place. Its entries must be filled.
 * @param corner Use only this corner if given.
 * @param placement If not null, receives the corner, coordinates, shift and text scale.
 * @param allow_shift Allow moving away from the corner before reducing the text.
 */
TLegend* PlaceLegend(TLegend* leg, double margin = kLegendMargin,
                     double text_size = GraphicsSize::current.text_size,
                     LegendBox* placement = nullptr, bool allow_shift = true);
TLegend* PlaceLegend(TLegend* leg, LegendPosition corner, double margin = kLegendMargin,
                     double text_size = GraphicsSize::current.text_size,
                     LegendBox* placement = nullptr, bool allow_shift = true);

/**
 * @brief Build a legend from the active pad and place it automatically (see PlaceLegend).
 */
TLegend* PutLegend(Option_t* option = "", double margin = kLegendMargin,
                   LegendBox* placement = nullptr);

/**
 * @brief Build a legend in a given corner of the active pad.
 *
 * With width or height <= 0 (default), the legend is sized to its content and placed as by
 * PlaceLegend restricted to that corner. Otherwise the given size in NDC is used as is.
 */
TLegend* PutLegend(LegendPosition leg_pos, Option_t* option = "", double width = 0.0,
                   double height = 0.0, LegendBox* placement = nullptr);

/**
 * @brief Style the X-axis of a ROOT object using the active pad's log setting.
 *
 * Call after SetLogx(). Log axes use kLogAxisLabelOffset; linear axes use the
 * current ROOT style. Call again after changing the pad's log setting.
 */
template <class GraphType>
void SetXAxis(GraphType* graph_object, Option_t* draw_option = "") {
  std::string option = draw_option;
  if (option.empty()) {
    if constexpr (std::is_base_of_v<TObject, GraphType>) {
      if (graph_object->GetDrawOption() != nullptr) {
        option = graph_object->GetDrawOption();
      }
    }
  }

  bool has_z = false;
  for (char c : option) {
    if (c == 'z' || c == 'Z') {
      has_z = true;
      break;
    }
  }

  if (has_z) {
    gPad->SetRightMargin(GraphicsSize::current.right_margin_with_palette *
                         GetHorizontalMarginScale());
  } else {
    gPad->SetRightMargin(GraphicsSize::current.right_margin * GetHorizontalMarginScale());
  }
  gPad->SetBottomMargin(GraphicsSize::current.bottom_margin);

  TAxis* axis = graph_object->GetXaxis();
  axis->SetTitleSize(GraphicsSize::current.text_size);
  axis->SetLabelSize(GraphicsSize::current.text_size);
  axis->SetLabelOffset(gPad->GetLogx() ? kLogAxisLabelOffset : gStyle->GetLabelOffset("X"));
  axis->SetTitleOffset(GraphicsSize::current.title_offset_x);
  axis->SetNdivisions(510);
  axis->SetDecimals(true);
  axis->CenterTitle();
}

/**
 * @brief Measure the maximum label width of an axis in NDC.
 *
 * Consistent with engineering-format scientific notation rules.
 */
double GetMaxLabelWidthNdc(TAxis* axis, bool is_y_axis = true, bool use_pad_limits = true,
                           double val_min_override = -1e300, double val_max_override = -1e300);

/**
 * @brief Dynamically optimize the left margin and Y-axis title offset for Y labels.
 *
 * Log Y reserves an extra quarter text height between its labels and title by
 * moving the frame/labels right while keeping the title position unchanged.
 */
void OptimizeYAxisLayout(TAxis* y_axis, double extra_label_shift = 0.0);

/**
 * @brief Keep X and Y tick labels inside the pad and apart from each other.
 *
 * First lowers the number of primary divisions of a linear axis whose numeric labels are
 * closer than half a text height to each other (secondary divisions are kept; set
 * SetNdivisions afterwards to override). Widens the right margin when the last X label would
 * be clipped at the pad edge. When the
 * first X label and the lowest Y label overlap at the bottom-left corner, moves only
 * those two numbers: X down and Y left by the same minimal pixel distance. Other
 * labels, titles, and the bottom margin stay in place. Log powers are checked
 * as separate base/exponent pieces so whitespace does not cause excess movement.
 * Called by SetYAxis (and so SetAxes) after the axes are styled.
 */
void AdjustAxisLabelSpace(TAxis* x_axis, TAxis* y_axis);
double GetYaxisLabelWidthNdc(IContainerWrapper* obj);
// Style offset corrected for the different linear/log Y painters.
double GetYAxisLabelOffset(TAxis* axis);

/**
 * @brief Style the Y-axis with the current ROOT style offset, then optimize layout.
 *
 * Uses the Y label offset from gStyle, scaled horizontally on wide pads, with a
 * correction for ROOT's extra log-Y label spacing. Call after SetLogy()
 * and again after changing the pad's log setting to update the layout.
 */
template <class GraphType>
void SetYAxis(GraphType* graph_object) {
  TAxis* axis = graph_object->GetYaxis();
  gPad->SetTopMargin(GraphicsSize::current.top_margin);
  // Start without a preset floor, including when restyling a previously wider layout.
  // OptimizeYAxisLayout and AdjustAxisLabelSpace reserve the measured space below.
  gPad->SetLeftMargin(0.0);

  axis->SetTitleSize(GraphicsSize::current.text_size);
  axis->SetLabelSize(GraphicsSize::current.text_size);
  axis->SetLabelOffset(GetYAxisLabelOffset(axis));
  axis->SetNdivisions(505);
  axis->SetDecimals(true);
  axis->CenterTitle();

  // Range/log changes must reach the painter before measuring its tick labels.
  // Otherwise restyling a graph after SetMinimum/SetMaximum can use the old width.
  gPad->Modified();
  gPad->Update();
  OptimizeYAxisLayout(axis);
  AdjustAxisLabelSpace(graph_object->GetXaxis(), axis);
}

template <class GraphType>
void SetZAxis(GraphType* graph_object) {
  TObject* obj = dynamic_cast<TObject*>(graph_object);
  if (obj == nullptr) return;

  TAxis* axis_for_attributes = nullptr;
  TAxis* axis_for_limits = nullptr;

  if (obj->InheritsFrom(TH1::Class())) {
    axis_for_attributes = dynamic_cast<TH1*>(obj)->GetZaxis();
    axis_for_limits = axis_for_attributes;
  } else if (obj->InheritsFrom(TGraph2D::Class())) {
    TGraph2D* g2d = dynamic_cast<TGraph2D*>(obj);
    axis_for_attributes = g2d->GetZaxis();
    if (g2d->GetHistogram() != nullptr) {
      axis_for_limits = g2d->GetHistogram()->GetZaxis();
    } else {
      axis_for_limits = g2d->GetZaxis();
    }
  }

  if (axis_for_attributes == nullptr || axis_for_limits == nullptr) return;

  double z_min = 0.0;
  double z_max = 0.0;
  if (obj->InheritsFrom(TH1::Class())) {
    TH1* h = dynamic_cast<TH1*>(obj);
    z_min = h->GetMinimum();
    z_max = h->GetMaximum();
  } else if (obj->InheritsFrom(TGraph2D::Class())) {
    TGraph2D* g2d = dynamic_cast<TGraph2D*>(obj);
    if (g2d->GetHistogram() != nullptr) {
      z_min = g2d->GetHistogram()->GetMinimum();
      z_max = g2d->GetHistogram()->GetMaximum();
    }
  }

  axis_for_attributes->SetTitleSize(GraphicsSize::current.text_size);
  axis_for_attributes->SetLabelSize(GraphicsSize::current.text_size);
  axis_for_attributes->SetTitleOffset(GraphicsSize::current.title_offset_x);
  axis_for_attributes->SetDecimals(true);
  axis_for_attributes->CenterTitle();

  if (axis_for_limits != axis_for_attributes) {
    axis_for_limits->SetTitleSize(GraphicsSize::current.text_size);
    axis_for_limits->SetLabelSize(GraphicsSize::current.text_size);
    axis_for_limits->SetTitleOffset(GraphicsSize::current.title_offset_x);
    axis_for_limits->SetDecimals(true);
    axis_for_limits->CenterTitle();
  }

  TPaletteAxis* palette = nullptr;
  if (obj->InheritsFrom(TH1::Class())) {
    TObject* pal_obj = dynamic_cast<TH1*>(obj)->GetListOfFunctions()->FindObject("palette");
    if (pal_obj != nullptr) {
      palette = static_cast<TPaletteAxis*>(pal_obj);
    }
  } else if (obj->InheritsFrom(TGraph2D::Class())) {
    TGraph2D* g2d = dynamic_cast<TGraph2D*>(obj);
    if (g2d->GetHistogram() != nullptr) {
      TObject* pal_obj = g2d->GetHistogram()->GetListOfFunctions()->FindObject("palette");
      if (pal_obj != nullptr) {
        palette = static_cast<TPaletteAxis*>(pal_obj);
      }
    }
  }

  if (palette != nullptr) {
    TGaxis* p_axis = palette->GetAxis();
    if (p_axis != nullptr) {
      p_axis->SetTitleSize(GraphicsSize::current.text_size);
      p_axis->SetLabelSize(GraphicsSize::current.text_size);

      const double label_width = GetMaxLabelWidthNdc(axis_for_limits, true, false, z_min, z_max);
      const double horizontal_scale = GetHorizontalMarginScale();
      const double tick_length = p_axis->GetTickSize() * horizontal_scale;
      const double title_size = p_axis->GetTitleSize();
      const double gap = 0.010 * horizontal_scale;
      const double distance_from_axis = tick_length + label_width + gap;
      // Give the outward-facing title a little more clearance from the Z labels.
      double title_offset = (distance_from_axis / title_size) * 0.60 + 0.30 * horizontal_scale;
      if (title_offset < 0.3 * horizontal_scale) {
        title_offset = 0.3 * horizontal_scale;
      }

      axis_for_attributes->SetTitleOffset(title_offset);
      axis_for_limits->SetTitleOffset(title_offset);
      p_axis->SetTitleOffset(title_offset);
      palette->SetTitleOffset(title_offset);
      axis_for_attributes->CenterTitle();
      axis_for_limits->CenterTitle();
      p_axis->CenterTitle();

      // Check if Z-axis requires an exponent multiplier at the top of the axis
      bool has_exponent = false;
      if (gPad->GetLogz() == 0 && !axis_for_limits->GetNoExponent()) {
        const double max_val = std::max(std::abs(z_min), std::abs(z_max));
        const int max_digits = TGaxis::GetMaxDigits();
        if (max_val != 0.0 &&
            (max_val >= std::pow(10.0, max_digits) || max_val < std::pow(10.0, -max_digits))) {
          has_exponent = true;
        }
      }

      const double required_margin =
          0.045 * horizontal_scale + distance_from_axis + title_size * horizontal_scale;

      if (gPad->GetRightMargin() < required_margin) {
        gPad->SetRightMargin(required_margin);
      }

      if (has_exponent) {
        const double required_top_margin = 0.065;
        if (gPad->GetTopMargin() < required_top_margin) {
          gPad->SetTopMargin(required_top_margin);
        }
      }
    }

    palette->SetX1NDC(1.0 - gPad->GetRightMargin() + 0.01 * GetHorizontalMarginScale());
    palette->SetX2NDC(1.0 - gPad->GetRightMargin() + 0.045 * GetHorizontalMarginScale());
    palette->SetY1NDC(gPad->GetBottomMargin());
    palette->SetY2NDC(1.0 - gPad->GetTopMargin());
  }
}

/**
 * Style and anchor a secondary numeric Y axis on the current frame. Its title
 * spacing follows the opposite title and tick labels. A null argument refreshes
 * the axis created by DrawRightYAxis, if present.
 */
void SetRightYAxis(TGaxis* axis = nullptr);

/**
 * Draw or update the current pad's secondary Y axis. The returned TGaxis is
 * owned by the pad. minimum and maximum are in secondary-axis units even on
 * a logarithmic primary pad. An invalid range returns nullptr.
 */
TGaxis* DrawRightYAxis(double minimum, double maximum, const std::string& title,
                       bool logarithmic = false);

template <class GraphType>
void SetAxes(GraphType* graph_object, Option_t* draw_option = "") {
  gPad->Update();
  SetXAxis(graph_object, draw_option);
  SetYAxis(graph_object);
  SetZAxis(graph_object);
  SetRightYAxis();
  gPad->Modified();
  gPad->Update();
}

// Instantiations compiled into the library for common types. Code using these types calls
// the compiled functions instead of instantiating the templates; in the ROOT interpreter this
// avoids JIT compilation (about 50 ms per type with ROOT 6.36). Other types still work through
// implicit instantiation. Source mode (roothelper_source.h) compiles everything in place.
#define ROOTHELPER_FOR_EACH_AXIS_TYPE(X)                                                         \
  X(TGraph)                                                                                      \
  X(TGraphErrors)                                                                                \
  X(TGraphAsymmErrors) X(TH1) X(TH1F) X(TH1D) X(TH1I) X(TH2) X(TH2F) X(TH2D) X(TH2I) X(TProfile) \
      X(TMultiGraph) X(THStack) X(TGraph2D)

#ifndef ROOTHELPER_USED_IN_INTERPRETER
#define ROOTHELPER_DECLARE_AXIS_INSTANTIATIONS(T)                             \
  extern template void SetXAxis<T>(T * graph_object, Option_t * draw_option); \
  extern template void SetYAxis<T>(T * graph_object);                         \
  extern template void SetZAxis<T>(T * graph_object);                         \
  extern template void SetAxes<T>(T * graph_object, Option_t * draw_option);
ROOTHELPER_FOR_EACH_AXIS_TYPE(ROOTHELPER_DECLARE_AXIS_INSTANTIATIONS)
#undef ROOTHELPER_DECLARE_AXIS_INSTANTIATIONS
#endif

TLine* DrawHorizontalLine(double y);
TLine* DrawVerticalLine(double x);

namespace publish {

template <class GraphType>
void SetMaxDigitX(GraphType* graph_object) {
  gPad->SetRightMargin(0.11);
  TAxis* axis = graph_object->GetXaxis();
  axis->SetMaxDigits(3);
}

template <class GraphType>
void SetMaxDigitY(GraphType* graph_object) {
  gPad->SetTopMargin(0.075);
  TAxis* axis = graph_object->GetYaxis();
  axis->SetMaxDigits(3);
}

template <class GraphType>
void SetTimeXAxis(GraphType* graph_object) {
  gPad->SetRightMargin(0.05);
  gPad->SetBottomMargin(0.19);

  TAxis* axis = graph_object->GetXaxis();
  axis->SetTitle("Datetime");
  axis->SetTimeFormat("#splitline{%H:%M}{%m/%d}");
  axis->SetTimeDisplay(1);
  axis->SetLabelSize(0.06);
  axis->SetLabelOffset(0.03);
  axis->SetTitleSize(0.06);
  axis->SetTitleOffset(1.6);
  axis->SetNdivisions(503);
  axis->CenterTitle(true);
}

template <class GraphType>
void SetYAxisFullWidth(GraphType* graph_object) {
  gPad->SetLeftMargin(0.185);
  TAxis* axis = graph_object->GetYaxis();
  axis->SetTitleOffset(1.4);
}

TMultiGraph* SetGraphColorsByRing(TMultiGraph* mg);
TMultiGraph* SetGraphMarkerStylesByRing(TMultiGraph* mg);

}  // namespace publish

TMultiGraph* SetMultigraphAxisFromMember(TMultiGraph* mg);

double FindX(const TGraph* g, double y, double x_start = 0.0, double x_end = 0.0);

template <class ObjectType>
std::vector<TCanvas*> DrawWithAutoRecreatorOfCanvas(const char* canvas_name_title, size_t n_pad_x,
                                                    size_t n_pad_y,
                                                    const std::vector<ObjectType*>& object_list,
                                                    const char* draw_option) {
  std::vector<TCanvas*> c_list;

  const size_t n_pad = n_pad_x * n_pad_y;
  size_t current_pad = n_pad + 1;
  for (size_t i = 0; i < object_list.size(); ++i) {
    TCanvas* c = nullptr;
    if (current_pad > n_pad) {
      c_list.push_back(new TCanvas(Form("%s_%zu", canvas_name_title, c_list.size()),
                                   Form("%s_%zu", canvas_name_title, c_list.size()), 700 * n_pad_x,
                                   500 * n_pad_y));
      c = c_list.back();
      c->Divide(n_pad_x, n_pad_y);
      current_pad = 1;
    } else {
      c = c_list.back();
    }
    c->cd(current_pad);
    object_list[i]->Draw(draw_option);
    ++current_pad;
  }

  return c_list;
}

template <class T, class ObjectType>
std::vector<TCanvas*> DrawWithAutoRecreatorOfCanvas(const char* canvas_name_title, size_t n_pad_x,
                                                    size_t n_pad_y,
                                                    const std::map<T, ObjectType*>& object_map,
                                                    const char* draw_option) {
  std::vector<ObjectType*> object_list;
  for (const auto& pair : object_map) {
    object_list.push_back(pair.second);
  }

  return DrawWithAutoRecreatorOfCanvas(canvas_name_title, n_pad_x, n_pad_y, object_list,
                                       draw_option);
}

template <class ConverterType>
TGraph* ConvertGraphYaxis(TGraph** g, ConverterType conversion_expr, const std::string& y_title) {
  for (size_t i = 0; i < (*g)->GetN(); ++i) {
    (*g)->GetY()[i] = conversion_expr((*g)->GetY()[i]);
  }
  (*g)->GetYaxis()->SetTitle(y_title.c_str());
  (*g)->SetBit(TGraph::kResetHisto);
  return *g;
}

TLatex* DrawLatexNdc(double x0, double y0, const std::string& content);

// --------------------------------------------------------------------------- //
// Sans-serif text symbols
// --------------------------------------------------------------------------- //
// TLatex draws Greek codes such as "#mu" from the (serif, slanted) Symbol font.
// These Latin-1 bytes are drawn in the *current* text font instead, so with font
// 42 they render upright and sans-serif. Prefer these namespaced constants to a
// preprocessor macro: a macro cannot live in a namespace and so risks clashing
// with names from other headers, whereas roothelper::kMicro cannot. Build the
// string at run time, e.g.:
//   axis->SetTitle((std::string("t (") + roothelper::kMicro + "s)").c_str());
inline constexpr char kMicro[] = "\xB5";      // micro sign  U+00B5
inline constexpr char kDegree[] = "\xB0";     // degree sign U+00B0
inline constexpr char kPlusMinus[] = "\xB1";  // plus-minus  U+00B1

}  // namespace roothelper

// Only when you need compile-time concatenation with adjacent string literals --
// e.g. "t (" RH_MICRO "s)" -- reach for a macro (named constants do not concatenate
// that way). Macros ignore namespaces, so this one is prefixed RH_ and #ifndef-
// guarded to minimise collisions; #undef it on your side if it ever clashes.
#ifndef RH_MICRO
#define RH_MICRO "\xB5"
#endif

#endif  // ROOTHELPER_GRAPHICS_H_
