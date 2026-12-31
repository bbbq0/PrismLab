# PrismLab

Move a light around glass prisms and mirrors, inspect the split beams in 2D or 3D, or give PrismLab an image and solve for the optical layout that projects it onto a flat detector. The C++17 workbench runs locally on 64-bit Windows.

**[Download for Windows x64](https://github.com/bbbq0/PrismLab/releases/latest/download/PrismLab-Windows-x64.zip)** · [Match an image](#match-an-image) · [Example layouts](examples/) · [Build from source](#build-and-run)

![Orbiting lamp and fixed glass blocks](examples/desktop/orbit.png)

## Try the moving light

Extract the [Windows ZIP](https://github.com/bbbq0/PrismLab/releases/latest/download/PrismLab-Windows-x64.zip) to a writable folder and open **Play.cmd** or **PrismLab.exe**. Keep the data and examples beside the executable.

1. Press **Orbit** or Space. The first source moves around the fixed optics and points inward. Use **Azimuth** to stop at a particular angle. **Hide optics** shows the illumination alone.
2. Choose **Ray paths** to inspect individual branches. Right-drag to orbit the view and scroll to zoom. **Top view** resets the camera. **Detector** shows light landing on the horizontal screen.
3. Drag an object center to move it. Scroll over the detector to change yaw. Select overlapping sources from **Scene objects** or use Tab. Add a lamp or an optic with the two add buttons. Click a number, enter a precise value and press Enter. Escape cancels entry.
4. Click the material or spectral mode to switch glasses or choose monochromatic light. A vertical dimension or rotation edit keeps the bottom clearance fixed. Set Z afterward to specify a different height. Delete removes a selection. Ctrl+Z undoes edits.
5. **Save as** writes the editable layout. **Render** traces a snapshot at higher sampling and opens its numbered folder in `runs`. The interactive display uses a shorter calculation during motion and refines after edits stop.

The presets replace the current layout. Save before switching. **Dispersion** isolates one prism. **Bench · 2D** traces a horizontal slice through an equilateral prism and a flat mirror. Only 3D mode has an area detector.

### What the video establishes

In the [reference clip](https://www.tiktok.com/t/ZPFveGFCa/), a flashlight travels around a track while the clear faceted blocks keep their positions. The room is dark by 8 seconds. Around 13.3 seconds a dense set of colored lines crosses the table. The example uses a circular trajectory, an inward-facing broadband source, and a 600 × 540 mm detector. Its dimensions, materials, spectrum, power and poses are modeling choices. The video gives no calibrated values for these quantities.

## Match an image

Open **Match image**. Choose a method, **Open image** or **Example**, then a material and a component budget. Choose **Solve placement**. The app reloads the saved layout and retraces it. Use **Open placement report** for a selectable plan, source settings, the target, the simulated image and the absolute linear RGB residual. **Edit layout** returns to the interactive editor. The report describes the saved solution at the time of the solve.

| Method | What moves | Good starting point |
| --- | --- | --- |
| Rails | One standard-size optic slides and rotates on each fixed beam. Only channel powers change at the emitters. | 6 rails for isolated colored marks |
| Strokes | The solver searches the center, orientation and width and length of nonoverlapping strips. Each uses a custom-sized optic and its own aperture. | 12 optics for line art |
| Panels | Adaptive rectangular subdivision selects useful regions. Each illuminated region has its own sized optic and source. | 108 regions for a simple icon or graphic |

Each aperture combines 638, 525 and 460 nm collimated channels. Their powers are nonnegative. In the glass designs a right-angle prism redirects the beam through total internal reflection. A mirror is an alternative. Custom layouts can require many shaped sources. Fine detail and smooth photographs can remain poor fits.

To use an interactive report, open its `report.html` from the extracted Windows ZIP. GitHub displays the HTML source when you follow a report link on the repository page.

![Target and simulation comparisons](examples/desktop/comparison.png)

| Synthetic 96 × 72 input | Optics used | Relative XYZ error after retracing | Files |
| --- | ---: | ---: | --- |
| Six colored marks | 6 | 9.94% | [Report](examples/rail/report.html) · [Rail settings](examples/rail/rail.csv) |
| Six-arm star | 12 | 26.98% | [Report](examples/star/report.html) · [Placements](examples/star/placements.csv) |
| Striped sunset | 52 | 12.64% | [Report](examples/sun/report.html) · [Placements](examples/sun/placements.csv) |

These raster targets were drawn from simple masks, independently of the tracer. For the marks, returning all six prisms to zero translation and tilt with the same optimized powers gives **139.09%** error. Refitting powers at that geometry gives **100%** error. The solver reduced it to **9.94%** by repositioning the prisms. See the [before image](examples/rail/neutral.png), [final image](examples/rail/prediction.png) and [numerical report](examples/rail/report.txt).

### Reconstruct the rail setup

The detector spans 600 × 450 mm. Six collimated RGB apertures sit at x = −375 mm and z = 320 mm, incident along +x. Each measures 18.75 mm along y and 37.5 mm along z. Rail centers are 84 mm apart. Each rail holds a right-angle N-BK7 prism with 50 mm legs and a 50 mm extrusion. The alternative mirror size is 75 × 50 × 3 mm. See [the layout](examples/rail/layout.scene).

| Rail y (mm) | Axis x (mm) | Rotation around +x from neutral |
| ---: | ---: | ---: |
| −210 | −137.5 | +6.7942° |
| −126 | −12.5 | +4.0888° |
| −42 | +112.5 | +1.3650° |
| +42 | +112.5 | −1.3650° |
| +126 | −12.5 | −4.0888° |
| +210 | −137.5 | −6.7942° |

For these prisms, neutral roll is 90°. The rail CSV uses rotation relative to neutral. The placement CSV uses absolute Euler angles. The example assumes ideal source planes and free space for the beams. It excludes aperture housings, alignment tolerances and mechanical supports.

The rail search uses the approximate footprint of a redirected rectangle to seed candidates, then traces a 525 nm pilot through each candidate and refines its pose against the residual image. After selecting poses, the solver traces the assembled scene for each channel with unit power. It fits those response images by nonnegative coordinate descent. It compares the rail fit with a neutral baseline and retains the better fit. This heuristic has no global optimum or uniqueness guarantee.

For verification the program reloads `layout.scene` and samples each aperture again at higher density. The fitting grids have roughly 6 samples per detector pixel along each aperture axis, or 7 for rails. The verification grid uses 13. This checks transfer to a denser discretization of the same physical model. It is not a measurement on a real bench.

The input is interpreted as sRGB. The program decodes to linear light, composites transparency over black, area-averages to at most 96 pixels on the long edge in the desktop app and retains the aspect ratio to integer rounding. Embedded camera profiles and EXIF orientation are not applied. The long detector edge is 600 mm. An input white pixel sets Y = 1, equivalent to 683 lux. Adjust all powers proportionally for a different reference brightness. Scores use `sqrt(sum ||predicted XYZ − target XYZ||² / sum ||target XYZ||²)` before display clipping. A perfect match scores zero. The error can exceed 100%.

## What the numbers mean

- **Transport.** A ray carries radiant power in watts. The tracer intersects convex faceted solids in 3D, tracks the containing material, applies Snell refraction and separates reflected and transmitted power using Fresnel amplitudes. Stokes polarization is rotated between incidence planes. Total internal reflection retains the phase difference between s and p. Reflected ghosts and repeated internal bounces contribute to the detector.
- **Dispersion and attenuation.** The Sellmeier equation uses wavelength in micrometers and refractive indices relative to air. Bulk attenuation uses `mu = −ln(tau25) / 25 mm` with logarithmic transmittance interpolation. Each segment multiplies power by `exp(−mu × distance)`. Air has unit relative index and an optional constant extinction coefficient. Mirror faces use an adjustable scalar power reflectance, default 0.94. This is an ideal specular mirror model.
- **Emission.** A lamp emits uniformly over its rectangular aperture and specified angular coordinates. The broadband option has constant radiant power per nm from 380 to 780 nm. Spectral endpoints receive half weight in trapezoidal integration. A wavelength entry represents a narrow line. Multiple coincident lines permit sampled spectra. Beam expansion distributes power across detector pixels geometrically. Adding a separate inverse-square multiplier would double count spreading.
- **Measurement.** The 3D detector is a finite, perfectly absorbing plane at z = 0. Pixel power divided by pixel area yields W/m². Spectral weighting by the CIE 1931 2° functions produces XYZ per unit area. Illuminance is 683 times the Y integral in lux. The detector measures incident light. A real camera also sees the surface reflectance, the environment and the camera response.
- **Display.** The app converts linear XYZ to linear sRGB with the D65 matrix, applies display exposure, clips to gamut and encodes sRGB. The live view and `table.png` also smooth sampling noise and compress highlights. `raw.png` omits smoothing and highlight compression but remains a clipped, encoded preview. Use `detector.csv` for numerical work. Light drawn in the paths view is a transport diagram and does not predict light scattered into an observer's eye.
- **Limits.** The engine uses incoherent geometrical optics. It excludes diffraction, interference fringes, surface roughness, fluorescence, wavefront errors, real coating spectra and scattering into the camera. The finite ray budget introduces sampling noise, especially for narrow features. Inspect `truncated_W` in the energy report and repeat with finer spectral steps and more samples for convergence. Rays stop at 32 interactions or one millionth of their launch power for quantitative exports. The live preview and ray diagram may use larger cutoffs.
- **Energy accounting.** Emitted power equals detected, absorbed, escaped and truncated power plus a floating-point residual. Escaped rays leave the modeled optical system or miss the detector. Closure is a consistency check. It does not by itself establish physical accuracy.

## Build and run

Use the Visual Studio 2022 C++ x64 toolchain and Windows SDK. The build script uses the Community installation when run outside a developer prompt. Run these commands from a [source checkout](https://github.com/bbbq0/PrismLab/tree/main) in a Windows command prompt. Use `start /wait` with a GUI executable to wait for file output.

```bat
build.cmd
start /wait "" PrismLab.exe --test examples
start /wait "" PrismLab.exe --ui-test examples\desktop
start /wait "" PrismLab.exe --render examples\preset1\layout.scene runs\orbit 3000 2
start /wait "" PrismLab.exe --solve examples\rail\dashes.png runs\marks 6 rail 1 96
start /wait "" PrismLab.exe --solve examples\star.png runs\lines 12 strokes 1 96
start /wait "" PrismLab.exe --solve examples\sun.png runs\sunset 108 panels 1 96
```

- `--render LAYOUT OUT [samplesPerWavelength=3000] [stepNm=2]` uses at most 1,000,000 samples per wavelength. The step must divide 400 and be between 1 and 20 nm. A 1 nm step uses all visible samples in the modeled band. The detector uses an 800-pixel long edge. Path diagrams cap the aperture sample count separately.
- `--solve IMAGE OUT [budget=64] [panels|strokes|rail] [material=1] [side=96]` accepts 1–512 components or regions, limited to 1–8 for rails. Materials are 1 for N-BK7, 2 for N-SF11 and 3 for a plane mirror. Set the long-edge cap from 8 to 256. Large custom layouts can take several minutes.
- The desktop app generates new output directories. Explicit command-line output paths reuse matching filenames. Choose a fresh path to keep previous results. A failure returns exit code 1 and appends a message to `errors.log`.
- `--test` exercises analytical Fresnel, Snell, attenuation, minimum-deviation, polarization, geometry, acceleration, image, energy and inverse-solver checks. With no destination, it creates a new folder in `runs`. `--ui-test` uses the included `examples` fixtures. See [the check log](examples/checks.txt).

The full-resolution detector CSVs for the two 3D presets are generated locally by `--test examples`. The smaller inverse-design detector CSVs ship with the examples. To build a portable ZIP from a Git checkout, run `.\package.ps1` in PowerShell. The script writes `dist/PrismLab-Windows-x64.zip`.

## Scene format

A layout is whitespace-delimited UTF-8 text. Blank lines and lines starting with `#` are ignored. Use one bench, any number of non-touching optics and at least one source.

```text
bench mode width height airExtinction exposure
shape glass x y z sizeX sizeY depth yaw pitch roll reflectance
lamp x y z yaw pitch roll width height fullFan fullSpread nm watts
```

Lengths are mm, angles are degrees and air extinction is in mm⁻¹. The origin is at detector center. In plan view +x points right, +y down and positive z measures height above the detector. Rotations use `Rz(yaw) Ry(pitch) Rx(roll)`. Positive pitch points the local +x axis downward. Sources emit along local +x. Width is along local y and height along local z. Both full angular ranges must be below 180°. A value of 0 nm selects the broadband source.

Each solid is extruded along local z. The specified center is the center of its local bounding rectangle and extrusion. The shape is `triangle` (isosceles, apex at +y), `right` (right angle at −x, −y), `hexagon` (six vertices on the specified ellipse), `block` or `mirror`. The glass field is 1 or 2. Mirrors ignore it and reflect at their outer faces. Leave a positive air gap between solids and between every solid and the detector. Source apertures must lie in air. For mode 2 all optics must be upright and span the common source height. The simulator ignores out-of-plane source settings in this mode.

## Reference data

The glass coefficients and internal transmittances come from SCHOTT [N-BK7](https://us.shop.schott.com/advanced-optics/en/Optical-Glass/SCHOTT-N-BK7/c/glass-SCHOTT%20N-BK7%C2%AE) and [N-SF11](https://us.shop.schott.com/advanced-optics/en/Optical-Glass/N-SF11/c/glass-N-SF11).

CIE 2019, [Colour-matching functions of CIE 1931 standard colorimetric observer](https://doi.org/10.25039/CIE.DS.xvudnb9b), International Commission on Illumination, Vienna. The [original table](https://www.cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer) is bundled unchanged under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) with [publisher metadata](CIE_xyz_1931_2deg.csv_metadata.json). The simulator uses the 380–780 nm portion.
