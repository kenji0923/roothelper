#!/usr/bin/env python3
"""Compare the cropped PDF pages against explicitly reviewed reference images."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

from PIL import Image, ImageChops, ImageStat, __version__ as pillow_version


RENDER_DPI = 96
PIXEL_TOLERANCE = 24
MAX_CHANGED_FRACTION = 0.001
MAX_MEAN_ERROR = 0.25


def compare_images(reference, actual):
    """Allow tiny rasterization noise, but reject displaced labels/frames and clipping."""
    if reference.size != actual.size:
        return {"passed": False, "reason": "image dimensions changed",
                "expected_size": list(reference.size), "actual_size": list(actual.size)}, None
    difference = ImageChops.difference(reference.convert("RGB"), actual.convert("RGB"))
    # Count a pixel if any channel differs: colored curves matter as much as black text.
    channels = difference.split()
    maximum = ImageChops.lighter(ImageChops.lighter(channels[0], channels[1]), channels[2])
    histogram = maximum.histogram()
    changed = sum(histogram[PIXEL_TOLERANCE + 1:])
    fraction = changed / (reference.width * reference.height)
    mean_error = sum(ImageStat.Stat(difference).mean) / 3.0
    return {"passed": fraction <= MAX_CHANGED_FRACTION and mean_error <= MAX_MEAN_ERROR,
            "changed_fraction": fraction, "mean_error": mean_error}, maximum


def render_pdf(pdf, output, pdftoppm):
    subprocess.run([pdftoppm, "-cropbox", "-r", str(RENDER_DPI), "-f", "1", "-l", "1",
                    "-singlefile", "-png", str(pdf), str(output.with_suffix(""))],
                   check=True, capture_output=True, text=True, timeout=30)
    with Image.open(output) as image:
        return image.convert("RGB")


def run(args):
    output = args.output.resolve()
    references = args.references.resolve()
    if output == references or references in output.parents or output in references.parents:
        raise ValueError("Reference and generated output directories must be separate")
    output.mkdir(parents=True, exist_ok=True)
    (output / "result.json").unlink(missing_ok=True)
    for directory in (output / "rendered", output / "differences"):
        if directory.exists():
            shutil.rmtree(directory)
        directory.mkdir()
    pdfs = {path.stem: path for path in args.figures.glob("*.pdf")}
    if not pdfs:
        raise ValueError(f"No test PDFs in {args.figures}")
    manifest_file = references / "manifest.json"
    manifest = json.loads(manifest_file.read_text()) if manifest_file.exists() else None
    if not args.update_references and manifest is None:
        raise ValueError("Reference manifest is missing; review the figures before creating it")
    if manifest is not None and (manifest.get("schema") != 1 or
                                 manifest.get("dpi") != RENDER_DPI):
        raise ValueError("Reference schema/DPI does not match the comparison tool")
    names = sorted(pdfs if args.update_references else set(pdfs) | set(manifest["cases"]))
    results = {}
    rendered = {}
    for name in names:
        if name not in pdfs:
            results[name] = {"passed": False, "reason": "expected PDF is missing"}
            continue
        if not args.update_references and name not in manifest["cases"]:
            results[name] = {"passed": False, "reason": "new PDF has no reviewed reference"}
            continue
        try:
            current = render_pdf(pdfs[name], output / "rendered" / (name + ".png"), args.pdftoppm)
            if args.update_references:
                rendered[name] = current
                results[name] = {"passed": True}
                continue
            with Image.open(references / (name + ".png")) as image:
                reference = image.convert("RGB")
            result, difference = compare_images(reference, current)
            results[name] = result
            if not result["passed"]:
                comparison = Image.new("RGB", (reference.width + current.width,
                                               max(reference.height, current.height)), "white")
                comparison.paste(reference, (0, 0))
                comparison.paste(current, (reference.width, 0))
                comparison.save(output / "differences" / (name + "_reference_actual.png"))
                if difference is not None:
                    difference.save(output / "differences" / (name + "_difference.png"))
        except (OSError, subprocess.SubprocessError) as error:
            results[name] = {"passed": False, "reason": str(error)}
    failures = {name: result for name, result in results.items() if not result["passed"]}
    environment = {
        "root": args.root_version,
        "pillow": pillow_version,
        "poppler": subprocess.run([args.pdftoppm, "-v"], capture_output=True, text=True,
                                  check=True).stderr.splitlines()[0],
    }
    if args.update_references and not failures:
        references.mkdir(parents=True, exist_ok=True)
        for name, image in rendered.items():
            image.save(references / (name + ".png"))
        # Remove only previously registered cases, not arbitrary files in this directory.
        if manifest:
            for name in set(manifest["cases"]) - set(rendered):
                (references / (name + ".png")).unlink(missing_ok=True)
        manifest_file.write_text(json.dumps({"schema": 1, "dpi": RENDER_DPI,
                                             "environment": environment,
                                             "cases": sorted(rendered)}, indent=2) + "\n")
    report = {"passed": not failures, "environment": environment,
              "reference_environment": manifest.get("environment") if manifest else None,
              "pixel_tolerance": PIXEL_TOLERANCE,
              "max_changed_fraction": MAX_CHANGED_FRACTION,
              "max_mean_error": MAX_MEAN_ERROR, "cases": results}
    (output / "result.json").write_text(json.dumps(report, indent=2) + "\n")
    for name, result in failures.items():
        print(f"FAIL {name}: {json.dumps(result)}")
    action = "Updated references for" if args.update_references else "Compared"
    print(f"{action} {len(results)} PDF figures; {len(failures)} failures. Report: {output / 'result.json'}")
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--figures", type=Path, required=True)
    parser.add_argument("--references", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--pdftoppm", default="pdftoppm")
    parser.add_argument("--root-version", default="unknown")
    parser.add_argument("--update-references", action="store_true",
                        help="Explicitly accept the current figures AFTER visual review")
    args = parser.parse_args()
    try:
        return run(args)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        print(f"Graphics regression could not run: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
