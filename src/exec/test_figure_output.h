#ifndef ROOTHELPER_SRC_EXEC_TEST_FIGURE_OUTPUT_H_
#define ROOTHELPER_SRC_EXEC_TEST_FIGURE_OUTPUT_H_

#include <TCanvas.h>
#include <roothelper/data_saver.h>

#include <filesystem>
#include <stdexcept>
#include <string>

namespace roothelper::test {

inline void CheckFigureFile(const std::filesystem::path& path) {
  if (!std::filesystem::is_regular_file(path) || std::filesystem::file_size(path) == 0) {
    throw std::runtime_error("Missing or empty test figure: " + path.string());
  }
}

// Every visual case has a descriptive PDF at the suite root and a matching PNG.
inline void WriteTestFigure(TCanvas* canvas, const std::string& name) {
  std::filesystem::create_directories("png");
  const auto pdf = std::filesystem::path(name + ".pdf");
  const auto png = std::filesystem::path("png") / (name + ".png");
  canvas->Modified();
  canvas->Update();
  canvas->Print(pdf.c_str());
  canvas->Print(png.c_str());
  CheckFigureFile(pdf);
  CheckFigureFile(png);
}

// Exercise DataSaver's real export path, then put its figures beside the other cases.
// ROOT object paths and the data.root file stay in the data-saver test directory.
inline void WriteTestFigure(DataSaver& saver, TCanvas* canvas, const std::string& name,
                            const std::filesystem::path& subdirectory = "") {
  saver.WriteCanvas(canvas, subdirectory);
  const auto source = saver.create_directories(subdirectory);
  const std::string canvas_name = canvas->GetName();
  const auto pdf = source / (canvas_name + ".pdf");
  const auto png = source / "png" / (canvas_name + ".png");
  CheckFigureFile(pdf);
  CheckFigureFile(png);
  std::filesystem::create_directories("png");
  std::filesystem::rename(pdf, name + ".pdf");
  std::filesystem::rename(png, std::filesystem::path("png") / (name + ".png"));
}

}  // namespace roothelper::test

#endif  // ROOTHELPER_SRC_EXEC_TEST_FIGURE_OUTPUT_H_
