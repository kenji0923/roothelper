// Checks that the last X label is kept inside the pad and that the first X label and the
// lowest Y label are separated at the bottom-left corner.

#include <TCanvas.h>
#include <TBufferFile.h>
#include <TLatex.h>
#include <TAxisModLab.h>
#include <TGraph.h>
#include <TROOT.h>
#include <TStyle.h>
#include <roothelper/graphics.h>

#include <cmath>
#include <cstdio>
#include <string>

#include "test_figure_output.h"

namespace {
TAxisModLab* FirstLabel(TAxis* axis) {
  if (axis->GetModifiedLabels() == nullptr) return nullptr;
  for (auto* object : *axis->GetModifiedLabels()) {
    auto* label = static_cast<TAxisModLab*>(object);
    if (label->GetLabNum() == 1) return label;
  }
  return nullptr;
}

std::pair<double, double> TextSize(TAxis* axis, const char* value) {
  TLatex text;
  text.SetTextFont(axis->GetLabelFont());
  text.SetTextSize(axis->GetLabelSize());
  text.SetTitle(value);
  UInt_t width = 0, height = 0;
  text.GetBoundingBox(width, height);
  return {width, height};
}
}  // namespace

int main() {
  gROOT->SetBatch(true);
  roothelper::Prepare();
  bool passed = true;

  // Range 0..10 puts labels on both ends of the X axis and "0" at the corner of both axes.
  TCanvas* c = roothelper::CreateCanvas("c_label_space", "c_label_space");
  TGraph* g = new TGraph();
  g->SetPoint(0, 0.0, 0.0);
  g->SetPoint(1, 10.0, 10.0);
  g->Draw("AL");
  g->GetXaxis()->SetLimits(0.0, 10.0);
  g->SetMinimum(0.0);
  g->SetMaximum(10.0);
  roothelper::SetAxes(g);

  if (!(gPad->GetRightMargin() > roothelper::GraphicsSize::current.right_margin)) {
    std::printf("FAIL: right margin was not widened (%g)\n", gPad->GetRightMargin());
    passed = false;
  }

  auto* x_first = FirstLabel(g->GetXaxis());
  auto* y_first = FirstLabel(g->GetYaxis());
  if (x_first == nullptr || y_first == nullptr) {
    std::puts("FAIL: missing corner label corrections");
    return 1;
  }
  // The default offsets, titles and margin must not move the remaining labels.
  if (std::abs(g->GetXaxis()->GetLabelOffset() - gStyle->GetLabelOffset("X")) > 1e-6 ||
      std::abs(g->GetYaxis()->GetLabelOffset() - gStyle->GetLabelOffset("Y")) > 1e-6 ||
      std::abs(g->GetXaxis()->GetTitleOffset() -
               roothelper::GraphicsSize::current.title_offset_x) > 1e-6 ||
      std::abs(gPad->GetBottomMargin() -
               roothelper::GraphicsSize::current.bottom_margin) > 1e-6 ||
      g->GetXaxis()->GetModifiedLabels()->GetSize() != 1 ||
      g->GetYaxis()->GetModifiedLabels()->GetSize() != 1) {
    std::puts("FAIL: corner correction moved more than the endpoint pair");
    passed = false;
  }
  const auto x_original = TextSize(g->GetXaxis(), "0");
  const auto y_original = TextSize(g->GetYaxis(), "0");
  const auto x_moved = TextSize(g->GetXaxis(), x_first->GetText());
  const auto y_moved = TextSize(g->GetYaxis(), y_first->GetText());
  // TLatex lower extends both over/under extents, but moves the glyph once.
  const double down = (x_moved.second - x_original.second) / 2.0;
  const double left = y_moved.first - y_original.first;
  if (!(down > 0 && down < 10) || std::abs(down - left) > 1 ||
      x_moved.first != x_original.first || y_moved.second != y_original.second) {
    std::printf("FAIL: endpoint displacement is not small/equal (down %g, left %g)\n",
                down, left);
    passed = false;
  }
  roothelper::test::WriteTestFigure(c, "axis_labels_corner_clearance");

  // Restyling must not accumulate shifts, including after ROOT serialization.
  const std::string x_text = x_first->GetText().Data();
  const std::string y_text = y_first->GetText().Data();
  const double right = gPad->GetRightMargin();
  roothelper::SetAxes(g);
  if (x_first->GetText() != x_text || y_first->GetText() != y_text ||
      std::abs(gPad->GetRightMargin() - right) > 1e-9) {
    std::puts("FAIL: restyling accumulated the corner shift");
    passed = false;
  }
  TBufferFile buffer(TBuffer::kWrite);
  buffer.WriteObject(g);
  buffer.SetReadMode();
  buffer.SetBufferOffset(0);
  auto* restored = static_cast<TGraph*>(buffer.ReadObjectAny(TGraph::Class()));
  auto* restored_canvas = roothelper::CreateCanvas("corner_roundtrip", "");
  restored->Draw("AL");
  roothelper::SetAxes(restored);
  if (FirstLabel(restored->GetXaxis())->GetText() != x_text ||
      FirstLabel(restored->GetYaxis())->GetText() != y_text) {
    std::puts("FAIL: ROOT round trip changed the corner correction");
    passed = false;
  }
  delete restored_canvas;
  delete restored;
  c->cd();

  // Changing the range must remove both now-unnecessary individual shifts.
  g->SetMinimum(-1.5);
  g->SetMaximum(1.5);
  roothelper::SetAxes(g);
  if (!x_first->GetText().IsNull() || !y_first->GetText().IsNull()) {
    std::puts("FAIL: stale endpoint text survived a range change");
    passed = false;
  }
  // Clear just the previous formatter's marked alignment; retain user color.
  g->GetXaxis()->ChangeLabel(1, -1, -1, 11, kRed);
  x_first->SetBit(BIT(20));
  roothelper::SetAxes(g);
  if (x_first->GetAlign() != -1 || x_first->GetColor() != kRed) {
    std::puts("FAIL: old automatic alignment was retained or user style was lost");
    passed = false;
  }
  g->SetMinimum(0.0);
  g->SetMaximum(10.0);
  g->GetXaxis()->ChangeLabel(1, -1, -1, 21);
  roothelper::SetAxes(g);
  if (x_first->GetAlign() != 21 || x_first->GetColor() != kRed ||
      !x_first->GetText().BeginsWith("#lower[")) {
    std::puts("FAIL: explicit alignment/color was overwritten or corner overlaps");
    passed = false;
  }
  // A user's replacement text must never be discarded by an automatic marker.
  g->GetXaxis()->ChangeLabel(1, -1, -1, -1, -1, -1, "Start");
  roothelper::SetAxes(g);
  if (x_first->GetText() != "Start" || !y_first->GetText().IsNull()) {
    std::puts("FAIL: user label text was overwritten");
    passed = false;
  }

  // Short labels keep the divisions; five-character labels every 0.005 over 0.05 are reduced.
  if (g->GetXaxis()->GetNdivisions() % 100 != 10) {
    std::printf("FAIL: divisions of uncrowded labels changed (%d)\n",
                g->GetXaxis()->GetNdivisions());
    passed = false;
  }
  TCanvas* cd = roothelper::CreateCanvas("c_label_crowded", "c_label_crowded");
  TGraph* gd = new TGraph();
  gd->SetPoint(0, 0.709, 0.0);
  gd->SetPoint(1, 0.759, 5.0);
  gd->Draw("AL");
  gd->GetXaxis()->SetLimits(0.709, 0.759);
  roothelper::SetAxes(gd);
  const int crowded_div = gd->GetXaxis()->GetNdivisions();
  if (!(crowded_div % 100 < 10) || crowded_div / 100 != 5) {
    std::printf("FAIL: crowded X divisions %d (want fewer primary, secondary kept)\n",
                crowded_div);
    passed = false;
  }
  roothelper::test::WriteTestFigure(cd, "axis_labels_crowded_divisions");

  // Exponent factors: X needs room right of the frame, Y above it.
  struct ExponentCase {
    const char* name;
    double x_max;
    double y_max;
    bool x_exponent;
    bool y_exponent;
  };
  const ExponentCase cases[] = {{"none", 10.0, 10.0, false, false},
                                {"x_large", 2e6, 10.0, true, false},
                                {"x_small", 3e-6, 10.0, true, false},
                                {"y_large", 10.0, 2e6, false, true},
                                {"y_small", 10.0, 3e-6, false, true}};
  for (const ExponentCase& e : cases) {
    TCanvas* ce = roothelper::CreateCanvas(e.name, e.name);
    TGraph* ge = new TGraph();
    ge->SetPoint(0, 0.0, 0.0);
    ge->SetPoint(1, e.x_max, e.y_max);
    ge->Draw("AL");
    ge->GetXaxis()->SetLimits(0.0, e.x_max);
    ge->SetMinimum(0.0);
    ge->SetMaximum(e.y_max);
    roothelper::SetAxes(ge);
    if (std::string(e.name) == "x_small") {
      auto* label = FirstLabel(ge->GetXaxis());
      if (label == nullptr || !label->GetText().EndsWith("{0.0}")) {
        std::puts("FAIL: moving an endpoint changed its decimal formatting");
        passed = false;
      }
    }
    // "x10^{n}" needs more than the last-label clipping alone (about 0.024 here).
    const bool wide_right = gPad->GetRightMargin() > 0.06;
    const bool tall_top = gPad->GetTopMargin() > roothelper::GraphicsSize::current.top_margin;
    if (wide_right != e.x_exponent || tall_top != e.y_exponent) {
      std::printf("FAIL: %s: right margin %g, top margin %g\n", e.name, gPad->GetRightMargin(),
                  gPad->GetTopMargin());
      passed = false;
    }
    roothelper::test::WriteTestFigure(ce, std::string("axis_exponent_") + e.name);
  }

  if (!passed) return 1;
  std::printf("Axis label space checks passed.\n");
  return 0;
}
