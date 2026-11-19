#include <TCanvas.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TLatex.h>
#include <TROOT.h>
#include <TStyle.h>
#include <roothelper/roothelper.h>

#include <algorithm>
#include <cmath>
#include <iostream>

#include "test_figure_output.h"

namespace {

bool CheckOffset(const TAxis* axis, double expected, const char* description) {
  if (std::abs(axis->GetLabelOffset() - expected) < 1.e-6) return true;
  std::cerr << description << ": expected " << expected << ", got "
            << axis->GetLabelOffset() << '\n';
  return false;
}

bool CheckLogTitleLabelWidth() {
  TCanvas canvas("log_title_width", "Log title width", 700, 465);
  canvas.SetLogy();
  auto* frame = canvas.DrawFrame(0.0, 1e-4, 1.0, 1e4, ";;Rod voltage noise");
  roothelper::SetAxes(frame);
  auto* axis = frame->GetYaxis();
  TLatex latex;
  latex.SetTextFont(axis->GetLabelFont());
  latex.SetTextSize(axis->GetLabelSize());
  auto width = [&](const char* label) {
    UInt_t w = 0, h = 0;
    latex.SetTitle(label);
    latex.GetBoundingBox(w, h);
    return w;
  };
  const double decade_width = roothelper::GetMaxLabelWidthNdc(axis) * canvas.GetWw();
  const double expected_width = std::max(width("10^{-4}"), width("10^{4}"));
  axis->SetNoExponent();
  const double decimal_width = roothelper::GetMaxLabelWidthNdc(axis) * canvas.GetWw();
  const double expected_decimal_width = std::max(width("0.0001"), width("10000"));
  if (std::abs(decade_width - expected_width) < 1.0 &&
      std::abs(decimal_width - expected_decimal_width) < 1.0) {
    return true;
  }
  std::cerr << "Log label widths in pixels (measured/expected): "
            << decade_width << "/" << expected_width << " (powers), "
            << decimal_width << "/" << expected_decimal_width << " (decimals)\n";
  return false;
}

}  // namespace

int main() {
  gROOT->SetBatch(true);
  roothelper::Prepare();
  // Non-default values verify that gStyle is retained after log corrections.
  gStyle->SetLabelOffset(0.012, "X");
  gStyle->SetLabelOffset(0.018, "Y");
  TCanvas canvas("log_axis_labels", "Log axis labels", 800, 600);
  canvas.Divide(2, 1);
  double x[] = {0.001, 0.01, 0.1};
  double y[] = {1., 10., 100.};
  TGraph graph(3, x, y);
  TGraph other(3, x, y);
  canvas.cd(1);
  graph.Draw("ALP");
  // Test linear, log-x, log-log, log-y, then the transition back to linear.
  const int modes[][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0}};
  const char* case_names[] = {"axis_scale_linear", "axis_scale_log_x", "axis_scale_log_xy",
                              "axis_scale_log_y", "axis_scale_restored_linear"};
  int case_index = 0;
  bool passed = true;
  for (const auto& mode : modes) {
    canvas.cd(1);
    gPad->SetLogx(mode[0]);
    gPad->SetLogy(mode[1]);
    gPad->Update();
    roothelper::SetAxes(&graph);
    passed &= CheckOffset(graph.GetXaxis(), mode[0] ? -0.010 : 0.012, "X offset");
    const double y_offset = graph.GetYaxis()->GetLabelOffset();
    if (mode[1]) {
      // The log painter adds spacing itself. Its correction must bring the
      // labels closer without modifying the global style or other pads.
      if (!(y_offset < 0.018 && y_offset > 0.0)) {
        std::cerr << "Log Y gap correction missing or excessive: " << y_offset << '\n';
        passed = false;
      }
    } else {
      passed &= CheckOffset(graph.GetYaxis(), 0.018, "Y offset");
    }
    // Styling a different, linear pad must not inherit the first pad's log state.
    canvas.cd(2);
    other.Draw("ALP");
    roothelper::SetXAxis(&other);
    roothelper::SetYAxis(&other);
    passed &= CheckOffset(other.GetXaxis(), 0.012, "Other pad X offset");
    passed &= CheckOffset(other.GetYaxis(), 0.018, "Other pad Y offset");
    roothelper::test::WriteTestFigure(&canvas, case_names[case_index++]);
  }
  passed &= CheckLogTitleLabelWidth();
  if (!passed) return 1;
  std::cout << "Log-axis offsets, linear reset, and pad isolation passed.\n";
  return 0;
}
