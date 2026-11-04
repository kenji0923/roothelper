#include <TCanvas.h>
#include <TF1.h>
#include <TGraph2D.h>
#include <TMath.h>
#include <TRandom.h>
#include <TROOT.h>
#include <roothelper/roothelper.h>

#include <cmath>
#include <iostream>
#include <string>

#include "test_figure_output.h"

namespace rh = roothelper;

TCanvas* create_test_canvas(rh::DataSaver& data_saver, std::string canvas_name,
                            const unsigned int n_pad_x = 1, const unsigned int n_pad_y = 1);
TCanvas* create_test_canvas_2d(rh::DataSaver& data_saver, std::string canvas_name,
                               double z_scale = 1.0);

double y_wave_offset = 0;

int main(int argc, char** argv) {
  gROOT->SetBatch(true);
  rh::Prepare();

  rh::DataSaver data_saver("data/graphics", true);

  /**
   * Single pad.
   * 8pt text size with 86mm width.
   * Increasing right margin of the pad for a label at the end of x-axis.
   */
  create_test_canvas(data_saver, "layout_single_pad_8pt_end_label");

  /**
   * Single pad.
   * More y-axis digits.
   */
  y_wave_offset = 10;
  create_test_canvas(data_saver, "layout_single_pad_y_digits_offset_10");

  /**
   * Single pad.
   * Many y-axis digits.
   */
  y_wave_offset = 100;
  create_test_canvas(data_saver, "layout_single_pad_y_digits_offset_100");

  /**
   * Single pad.
   * Large Y values using scientific notation exponent.
   */
  y_wave_offset = 1000000.0;
  create_test_canvas(data_saver, "layout_single_pad_y_exponent");

  /**
   * Four pads.
   * Only positive y-values.
   */
  y_wave_offset = +1.5;
  create_test_canvas(data_saver, "layout_four_pads_8pt", 2, 2);

  /**
   * Six pads.
   * Only negative y-values.
   */
  y_wave_offset = -1.5;
  create_test_canvas(data_saver, "layout_six_pads_8pt", 3, 2);

  // /**
  //  * Single pad.
  //  * 10pt text size with 86mm width.
  //  * Increasing right margin of the pad for a label at the end of x-axis.
  //  */
  // rh::GraphicsSize::current = rh::g_size_10pt;
  // create_test_canvas(data_saver, "SinglePad_10pt_LabelAtXend");

  /**
   * 2D graph with COLZ.
   * 8pt text size.
   */
  rh::GraphicsSize::current = rh::g_size_8pt;
  create_test_canvas_2d(data_saver, "palette_graph2d");

  /**
   * 2D graph with COLZ and many Z-axis digits.
   */
  create_test_canvas_2d(data_saver, "palette_graph2d_z_exponent", 1000000.0);

  return 0;
}

TCanvas* create_test_canvas(rh::DataSaver& data_saver, std::string canvas_name,
                            const unsigned int n_pad_x, const unsigned int n_pad_y) {
  const std::string figure_name = canvas_name;
  canvas_name = std::string("c_") + canvas_name;
  TCanvas* c = rh::CreateCanvas(canvas_name.c_str(), canvas_name.c_str(), n_pad_x, n_pad_y);

  TF1* f_wave = new TF1(
      "f_wave",
      [](const double* x, const double* p) {
        return p[0] * TMath::Sin(TMath::TwoPi() * p[1] * x[0]) + p[2];
      },
      0, 1, 3);
  f_wave->SetLineWidth(1);

  for (int i_pad = 0; i_pad < n_pad_x * n_pad_y; ++i_pad) {
    c->cd(1 + i_pad);

    f_wave->SetLineColor(rh::GetColorInRing(i_pad));
    f_wave->SetParameters(1, 4, y_wave_offset);
    TF1* f_wave_copy = f_wave->DrawCopy("L");
    rh::SetAxes(f_wave_copy);
    f_wave_copy->GetXaxis()->SetTitle("Time (s)");
    f_wave_copy->GetYaxis()->SetTitle("Signal (arb. units)");
  }

  rh::test::WriteTestFigure(data_saver, c, figure_name);

  return c;
}

TCanvas* create_test_canvas_2d(rh::DataSaver& data_saver, std::string canvas_name, double z_scale) {
  const std::string figure_name = canvas_name;
  canvas_name = std::string("c_") + canvas_name;
  TCanvas* c = rh::CreateCanvas(canvas_name.c_str(), "TGraph2D Test with COLZ");

  TGraph2D* g = new TGraph2D();
  g->SetName("g_2d");
  g->SetTitle("TGraph2D COLZ test;X coordinate;Y coordinate;Intensity (arb. units)");

  TRandom r;
  int n = 200;
  for (int i = 0; i < n; ++i) {
    double x = r.Uniform(-2, 2);
    double y = r.Uniform(-2, 2);
    double z = z_scale * (x * x * std::exp(-x * x - y * y));
    g->SetPoint(i, x, y, z);
  }

  g->Draw("COLZ");
  rh::SetAxes(g, "COLZ");

  c->Update();
  rh::test::WriteTestFigure(data_saver, c, figure_name);

  return c;
}
