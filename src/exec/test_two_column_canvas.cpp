// Two-column figures keep the physical text size and horizontal spacing of one
// column.
#include <TAxisModLab.h>
#include <TCanvas.h>
#include <TGraph.h>
#include <TH2D.h>
#include <TImage.h>
#include <TLegend.h>
#include <TPaletteAxis.h>
#include <TROOT.h>
#include <roothelper/graphics.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>

#include "test_figure_output.h"

namespace {
bool passed = true;

void CheckNear(double actual, double expected, const char* label,
               double tolerance = 0.01) {
  if (std::abs(actual - expected) <= tolerance) return;
  std::printf("FAIL: %s: %g, expected %g\n", label, actual, expected);
  passed = false;
}

struct Layout {
  double left_px, right_px, bottom_px, top_px, title_distance_px, label_gap_px;
  double text_px;
};

Layout ReadLayout(const TGraph& graph) {
  const double w = gPad->GetWw() * gPad->GetAbsWNDC();
  const double h = gPad->GetWh() * gPad->GetAbsHNDC();
  return {gPad->GetLeftMargin() * w,
          gPad->GetRightMargin() * w,
          gPad->GetBottomMargin() * h,
          gPad->GetTopMargin() * h,
          1.6 * graph.GetYaxis()->GetTitleOffset() *
              graph.GetYaxis()->GetTitleSize() * w,
          graph.GetYaxis()->GetLabelOffset() * w,
          graph.GetYaxis()->GetLabelSize() * std::min(w, h)};
}

void Compare(const Layout& actual, const Layout& expected) {
  CheckNear(actual.left_px, expected.left_px, "Left margin (px)");
  CheckNear(actual.right_px, expected.right_px, "Right margin (px)");
  CheckNear(actual.bottom_px, expected.bottom_px, "Bottom margin (px)");
  CheckNear(actual.top_px, expected.top_px, "Top margin (px)");
  CheckNear(actual.title_distance_px, expected.title_distance_px,
            "Y title distance (px)");
  CheckNear(actual.label_gap_px, expected.label_gap_px, "Y label gap (px)");
  CheckNear(actual.text_px, expected.text_px, "Text size (px)");
}

TGraph* DrawGraph() {
  auto* graph = new TGraph();
  graph->SetTitle("Example signal;Time (s);Frequency offset (MHz)");
  graph->SetLineColor(roothelper::GetColorInRing(0));
  graph->SetLineWidth(1);
  for (int i = 0; i <= 400; ++i) {
    const double t = i / 40.0;
    graph->SetPoint(i, t, std::exp(-t / 5.0) * std::sin(4.0 * t));
  }
  graph->Draw("AL");
  graph->GetXaxis()->SetLimits(0.0, 10.0);
  graph->SetMinimum(-1.5);
  graph->SetMaximum(1.5);
  roothelper::SetAxes(graph);
  return graph;
}

// Use separate ink colours to measure each title and the widest tick label on
// a rendered frame. The same measurement runs from each outer edge inward.
struct AxisInk {
  int first_label, last_label, first_title, last_title;
};

AxisInk MeasureInk(TImage* image, int frame, bool right) {
  const int width = image->GetWidth();
  const UInt_t* pixels = image->GetArgbArray();
  AxisInk ink{width, -1, width, -1};
  for (int y = 0; y < static_cast<int>(image->GetHeight()); ++y) {
    for (int x = right ? frame : 0; x < (right ? width : frame); ++x) {
      const UInt_t color = pixels[y * width + x];
      const int red = (color >> 16) & 255, green = (color >> 8) & 255, blue = color & 255;
      const int from_edge = right ? width - 1 - x : x;
      if (green < 90 && red > 150 && blue < 90) {
        ink.first_label = std::min(ink.first_label, from_edge);
        ink.last_label = std::max(ink.last_label, from_edge);
      }
      if (green < 90 && red < 90 && blue > 150) {
        ink.first_title = std::min(ink.first_title, from_edge);
        ink.last_title = std::max(ink.last_title, from_edge);
      }
    }
  }
  return ink;
}

void CheckSecondaryScale(int width, bool log_primary, bool log_secondary) {
  std::unique_ptr<TCanvas> canvas(roothelper::CreateCanvas(
      "right_scale", "Secondary Y scale", 1, 1, width, 500));
  canvas->SetLogy(log_primary);
  const double minimum = log_primary ? 3.63e-12 : -1.5;
  const double maximum = log_primary ? .275 : 1.5;
  auto* frame = canvas->DrawFrame(.68, minimum, 1.96, maximum);
  auto* primary = frame->GetYaxis();
  primary->SetTitle("Transverse dipole strength (D^{2})");
  primary->SetTitleColor(kBlue);
  primary->SetLabelColor(kRed);
  roothelper::SetAxes(frame);
  auto* axis = roothelper::DrawRightYAxis(log_secondary ? 6.92e-5 : 0.0,
                                          log_secondary ? 1.445 : 2.5,
                                          "Pre-gate power per tooth (mW)", log_secondary);
  if (!axis) {
    std::puts("FAIL: missing secondary axis");
    passed = false;
    return;
  }
  axis->SetTitleColor(kBlue);
  axis->SetLabelColor(kRed);
  const double right = canvas->GetRightMargin();
  roothelper::SetAxes(frame);
  CheckNear(canvas->GetRightMargin(), right, "Restyled secondary margin");
  CheckNear(axis->GetY1(), minimum, "Secondary lower endpoint on primary axis", 1.e-12);
  CheckNear(axis->GetY2(), maximum, "Secondary upper endpoint on primary axis");
  if (axis != roothelper::DrawRightYAxis(axis->GetWmin(), axis->GetWmax(),
                                        axis->GetTitle(), log_secondary) ||
      roothelper::DrawRightYAxis(0.0, 1.0, "", true) != nullptr ||
      roothelper::DrawRightYAxis(0.0, std::numeric_limits<double>::infinity(), "") != nullptr) {
    std::puts("FAIL: secondary axis reuse or log range validation");
    passed = false;
  }
  const auto corner = roothelper::LegendPosition::TopRight;
  const auto box = roothelper::GetMaxLegendBox(corner, 0.0);
  const auto without_axis = roothelper::GetMaxLegendBox(corner, 0.0, axis);
  CheckNear(box.x1, without_axis.x1, "Right scale must leave frame available to annotations", 1.e-7);
  CheckNear(box.y1, without_axis.y1, "Right scale must leave full label height", 1.e-7);

  std::unique_ptr<TImage> image(TImage::Create());
  image->FromPad(canvas.get());
  const int frame_left = canvas->XtoAbsPixel(canvas->GetUxmin());
  const int frame_right = canvas->XtoAbsPixel(canvas->GetUxmax());
  const auto left_ink = MeasureInk(image.get(), frame_left, false);
  const auto right_ink = MeasureInk(image.get(), frame_right, true);
  const int tick_gap = width - 1 - right_ink.last_label - frame_right;
  const int left_gap = left_ink.first_label - left_ink.last_title;
  const int right_gap = right_ink.first_label - right_ink.last_title;
  // Allow for rasterized glyph bearings and pixel rounding at either side.
  if (left_ink.last_label < 0 || right_ink.last_label < 0 ||
      left_ink.last_title < 0 || right_ink.last_title < 0 ||
      tick_gap < 2 || tick_gap > 11 || left_gap <= 0 || right_gap <= 0 ||
      right_ink.first_title <= 0 || std::abs(right_gap - left_gap) > 3 ||
      std::abs(right_ink.first_title - left_ink.first_title) > 3) {
    std::printf("FAIL: %d px, log=(%d,%d), right tick gap %d, label/title gaps %d/%d, "
                "outer gaps %d/%d px\n",
                width, log_primary, log_secondary, tick_gap, left_gap, right_gap,
                left_ink.first_title, right_ink.first_title);
    passed = false;
  }
}

TPaletteAxis* DrawPalette(const std::string& name) {
  auto* hist = new TH2D(
      name.c_str(), ";Time (s);Frequency offset (MHz);Intensity (arb. units)",
      100, 0, 10, 50, -1.5, 1.5);
  hist->SetDirectory(nullptr);
  for (int i = 1; i <= 100; ++i) {
    for (int j = 1; j <= 50; ++j) hist->SetBinContent(i, j, i + j);
  }
  hist->Draw("COLZ");
  roothelper::SetAxes(hist, "COLZ");
  return static_cast<TPaletteAxis*>(
      hist->GetListOfFunctions()->FindObject("palette"));
}
}  // namespace

int main() {
  gROOT->SetBatch(true);
  roothelper::Prepare();
  const roothelper::GraphicsSize sizes[] = {roothelper::kGraphicsSize8pt,
                                            roothelper::kGraphicsSize10pt,
                                            roothelper::kGraphicsSize11pt};
  const char* preset_names[] = {"8pt", "10pt", "11pt"};
  for (int i = 0; i < 3; ++i) {
    roothelper::GraphicsSize::current = sizes[i];
    const std::string suffix = preset_names[i];
    auto* normal =
        roothelper::CreateCanvas("normal_" + suffix, "Single column");
    auto* normal_graph = DrawGraph();
    const Layout reference = ReadLayout(*normal_graph);
    // Short labels need about 81 px at 8 pt, not the former fixed 98 px floor.
    // Keep a little font-metric tolerance without copying the layout formula.
    if (i == 0 && !(reference.left_px > 70 && reference.left_px < 90)) {
      std::printf("FAIL: short-label margin is not content-sized (%g px)\n",
                  reference.left_px);
      passed = false;
    }
    // A previous manual margin must not become a minimum on the next automatic layout.
    normal->SetLeftMargin(0.4);
    roothelper::SetAxes(normal_graph);
    Compare(ReadLayout(*normal_graph), reference);

    auto* wide =
        roothelper::CreateTwoColumnCanvas("wide_" + suffix, "Two columns");
    CheckNear(wide->GetWw(), 1400, "Canvas width");
    CheckNear(wide->GetWh(), 500, "Canvas height");
    CheckNear(roothelper::GetHorizontalMarginScale(), 0.5,
              "Wide horizontal scale");
    // The canvas itself is the one drawing pad, not a two-pad grid.
    for (auto* object : *wide->GetListOfPrimitives()) {
      if (object->InheritsFrom(TPad::Class())) {
        std::printf("FAIL: two-column canvas was divided\n");
        passed = false;
      }
    }
    auto* graph = DrawGraph();
    Compare(ReadLayout(*graph), reference);
    roothelper::SetAxes(graph);
    Compare(ReadLayout(*graph), reference);
    auto* legend = roothelper::PutLegend();
    CheckNear(legend->GetBorderSize(), 0, "Legend border");
    roothelper::test::WriteTestFigure(wide, "two_column_" + suffix + "_1400x500");
    roothelper::test::WriteTestFigure(normal, "single_column_" + suffix + "_700x500");

    // Repainting after a resize must not retain the previous wide-pad margin.
    wide->SetCanvasSize(700, 500);
    wide->cd();
    roothelper::SetAxes(graph);
    Compare(ReadLayout(*graph), reference);
    // Styling a wide canvas must not change the reference preset or other pads.
    normal->cd();
    roothelper::SetAxes(normal_graph);
    Compare(ReadLayout(*normal_graph), reference);
    CheckNear(roothelper::GraphicsSize::current.left_margin,
              sizes[i].left_margin, "Global left margin unchanged");

    // The same 1400 x 500 canvas divided into two columns has reference-sized
    // pads.
    auto* grid =
        roothelper::CreateCanvas("grid_" + suffix, "Two separate pads", 2, 1);
    grid->cd(2);
    auto* grid_graph = DrawGraph();
    Compare(ReadLayout(*grid_graph), reference);
    delete grid;
    delete wide;
    delete normal;
  }

  roothelper::GraphicsSize::current = roothelper::kGraphicsSize8pt;
  auto* normal =
      roothelper::CreateCanvas("palette_normal", "Single column palette");
  auto* normal_palette = DrawPalette("normal_hist");
  const double normal_right = gPad->GetRightMargin() * 700;
  const double normal_width =
      (normal_palette->GetX2NDC() - normal_palette->GetX1NDC()) * 700;
  const double normal_title = normal_palette->GetAxis()->GetTitleOffset() * 700;
  const double title_distance = normal_title * normal_palette->GetAxis()->GetTitleSize() * 1.6;
  if (!(normal_right > 125 && normal_right < 138 && title_distance > 80 && title_distance < 85)) {
    std::printf("FAIL: palette title/margin not tightened (%g, %g px)\n",
                title_distance, normal_right);
    passed = false;
  }
  auto* wide =
      roothelper::CreateTwoColumnCanvas("palette_wide", "Two column palette");
  auto* wide_palette = DrawPalette("wide_hist");
  CheckNear(gPad->GetRightMargin() * 1400, normal_right,
            "Palette right margin (px)");
  CheckNear((wide_palette->GetX2NDC() - wide_palette->GetX1NDC()) * 1400,
            normal_width, "Palette width (px)");
  CheckNear(wide_palette->GetAxis()->GetTitleOffset() * 1400, normal_title,
            "Palette title offset");
  roothelper::test::WriteTestFigure(wide, "two_column_palette");
  roothelper::test::WriteTestFigure(normal, "single_column_palette");
  delete wide;
  delete normal;
  // Wide axes also retain measured space for long labels and exponent factors.
  auto* labels =
      roothelper::CreateTwoColumnCanvas("wide_labels", "Long labels");
  auto* graph = DrawGraph();
  graph->GetXaxis()->SetLimits(0.0, 2e6);
  graph->SetMinimum(0.0);
  graph->SetMaximum(2e6);
  roothelper::SetAxes(graph);
  const Layout exponent_layout = ReadLayout(*graph);
  roothelper::SetAxes(graph);
  Compare(ReadLayout(*graph), exponent_layout);
  if (exponent_layout.left_px < 110) {
    std::puts("FAIL: restyling a changed range measured stale Y labels");
    passed = false;
  }
  if (gPad->GetRightMargin() * 1400 < 40 || gPad->GetTopMargin() * 500 < 25) {
    std::puts("FAIL: insufficient exponent space on a wide pad");
    passed = false;
  }
  roothelper::test::WriteTestFigure(labels, "two_column_exponents");
  graph->GetXaxis()->SetLimits(0.001, 10);
  graph->SetMinimum(0.001);
  graph->SetMaximum(10);
  labels->SetLogx();
  labels->SetLogy();
  roothelper::SetAxes(graph);
  const Layout log_layout = ReadLayout(*graph);
  // Check the frame and the title separately in canvas pixels.
  CheckNear(log_layout.left_px - log_layout.title_distance_px, 28.20,
            "Log Y title position (px)", 1.0);
  if (!(log_layout.left_px > 101.5 && log_layout.left_px < 107.5)) {
    std::puts("FAIL: log frame does not reserve the measured label width");
    passed = false;
  }
  const auto* x_corner = static_cast<TAxisModLab*>(
      graph->GetXaxis()->GetModifiedLabels()->First());
  double lower = 0.0;
  if (std::sscanf(x_corner->GetText().Data(), "#lower[%lf]", &lower) != 1 ||
      !(lower > 0.0 && lower < 0.30)) {
    std::puts("FAIL: log corner correction is missing or excessive");
    passed = false;
  }
  const TString x_corner_text = x_corner->GetText();
  roothelper::SetAxes(graph);
  if (x_corner->GetText() != x_corner_text) {
    std::puts("FAIL: log corner correction accumulates on restyling");
    passed = false;
  }
  Compare(ReadLayout(*graph), log_layout);
  roothelper::test::WriteTestFigure(labels, "two_column_log_axes");
  labels->SetCanvasSize(700, 500);
  roothelper::SetAxes(graph);
  const Layout narrow_log_layout = ReadLayout(*graph);
  CheckNear(narrow_log_layout.left_px, log_layout.left_px,
            "Log frame position after resize");
  CheckNear(narrow_log_layout.title_distance_px, log_layout.title_distance_px,
            "Log title distance after resize");
  if (x_corner->GetText() != x_corner_text) {
    std::puts("FAIL: log corner displacement changed with canvas width");
    passed = false;
  }
  delete labels;
  for (int width : {700, 1400}) {
    for (const bool log_primary : {false, true}) {
      CheckSecondaryScale(width, log_primary, false);
      CheckSecondaryScale(width, log_primary, true);
    }
  }
  if (!passed) return 1;
  std::puts(
      "Two-column size, pad isolation, spacing, resize and palette checks "
      "passed.");
  return 0;
}
