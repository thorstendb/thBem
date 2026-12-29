// All fixed numbers of the method, each with its reason. No other file contains such a number.
// Lengths are relative to the longer side of the trough unless stated otherwise.
#pragma once

namespace thbem::settings {

// --- Limits of the model (section "Modell") ---

/// Smallest radius. Point electrodes that feed current are calculated as a circle of this radius.
inline constexpr double minimum_radius = 1.0 / 1000;
/// Smallest thickness, width and height of bodies.
inline constexpr double minimum_thickness = 1.0 / 100;
/// Smallest gap between two objects. Narrow gaps need very many panels.
inline constexpr double minimum_gap = 1.0 / 500;
/// Point probes may miss the trough wall by this much, for example because of rounded input.
inline constexpr double probe_tolerance = 1e-6;
/// Magnets and wires may touch. Overlaps up to about this much are taken for rounded input.
inline constexpr double touching_tolerance = 1e-4;
/// Two points closer than this are the same corner.
inline constexpr double same_point = 1e-9;

// --- Panels and mesh (sections "Randstücke" and "Vernetzung") ---

/// p, the number of Legendre polynomials per panel. 8 gives 1e-6 V, 10 gives 1e-7 V, more is not needed.
inline constexpr int polynomials = 10;
/// p of the second calculation that shows how accurate the first one is.
inline constexpr int coarse_polynomials = 8;
/// Size of the arrays. The tests calculate their reference values with up to 20 polynomials.
inline constexpr int maximum_polynomials = 24;
/// Largest corner exponent beta.
inline constexpr int maximum_beta = 4;
/// Corners that bend less than this many degrees need no corner exponent.
inline constexpr double almost_straight_degrees = 20;
/// A panel is at most this many times as long as its distance to the next part it does not touch.
inline constexpr double panel_length_per_distance = 2;
/// Points of a panel at which that distance is measured.
inline constexpr int distance_samples = 9;
/// Longest arc of one panel in degrees.
inline constexpr double maximum_panel_arc_degrees = 90;
/// The same for magnets. Shorter arcs cost no unknowns there and make the known current exact to 1e-9.
inline constexpr double maximum_magnet_arc_degrees = 45;
/// Largest number M of waves on a circle.
inline constexpr int maximum_waves = 256;
/// Digits the waves of a circle have to resolve per polynomial.
inline constexpr double wave_digits_per_polynomial = 0.75;

// --- Solver (section "Lösen") ---

/// The matrix of 8192 unknowns takes 0.5 GB.
inline constexpr int maximum_unknowns = 8192;
/// OpenBLAS becomes slower with more threads for matrices of our size.
inline constexpr int maximum_blas_threads = 4;

// --- Series for distant panels (section "Weit entfernte Randstücke") ---

/// A panel is distant if the point is this many times its size h away.
inline constexpr double far_distance = 2.5;
/// Largest number K of terms.
inline constexpr int far_terms = 24;
/// ln(1e8): terms and recursions stop when the rest is 1e-8 of the first term.
inline constexpr double far_digits = 18.4;
/// Gauss points for the moments of a panel.
inline constexpr int far_gauss_points = 32;

// --- Evaluation (section "Auswertung") ---

/// Points closer than this to a boundary count as being on it.
inline constexpr double on_boundary = 1e-12;
/// Points on a boundary are moved this far into the region before the field is calculated.
inline constexpr double boundary_offset = 1e-10;

// --- Lines (sections "Äquipotentiallinien" and "Feldlinien") ---

/// Cells of the coarse grid along the longer side.
inline constexpr int grid_cells = 50;
/// Each cell is quartered at most this many times.
inline constexpr int maximum_refinements = 6;
/// Cells that contain a boundary are always quartered this many times.
inline constexpr int boundary_refinements = 3;
/// Cells are quartered if voltage and field of two corners disagree by more than this part of the spacing.
inline constexpr double refinement_limit = 0.2;
/// Accuracy of a point on an equipotential line, relative to the spacing.
inline constexpr double crossing_accuracy = 1e-6;
/// Default number of equipotential lines and of field lines.
inline constexpr int default_lines = 20;
inline constexpr int maximum_lines = 200;
/// Default number of field lines of magnets. More than for the trough, because many stay inside the magnets.
inline constexpr int default_magnet_lines = 30;
/// Points of every panel of a magnet and of every side of the window at which the range of A is searched.
inline constexpr int extreme_samples_per_panel = 9;
inline constexpr int extreme_samples_per_side = 25;
/// Allowed error per step and longest step of a field line.
inline constexpr double field_line_error = 1e-5;
inline constexpr double field_line_step = 1.0 / 25;
inline constexpr int field_line_maximum_steps = 2000;

// --- Checks (section "Genauigkeit") ---

/// The currents of all electrodes add up to zero. A larger relative sum means that something went wrong.
inline constexpr double maximum_current_sum = 1e-3;

}  // namespace thbem::settings
