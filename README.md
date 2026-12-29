# thBem

thBem calculates the electric field in an electrolytic trough: a basin of water with electrodes, seen from
above. It shows the equipotential lines and field lines and follows live while you drag the trough,
electrodes and obstacles with the mouse.

![thBem with a rectangle and a circle as obstacles between two electrodes](vorschau/zwei-stoerkoerper.png)

*Two obstacles between electrodes at 30 V and 0 V: the rectangle conducts 8 times better than the water, the
circle insulates. Blue lines are equipotential lines, gray ones field lines.*

Inside it solves the two-dimensional Laplace equation with the boundary element method. All formulas are
written out in this project, only the system of linear equations is left to LAPACK. A typical model is solved
in 10 milliseconds with an average error of less than 0.000001 V.

## Quick start

You need CMake 3.24 or newer, a C++20 compiler and Node.js 24. The first build downloads all libraries.

```
cmake --preset macos
cmake --build --preset macos
./build/macos/app/thbem
```

Then open http://127.0.0.1:8080 in a browser. Ctrl+C ends the program.

- Start with an example: `./build/macos/app/thbem -i examples/everything.json`
- Port already in use: `./build/macos/app/thbem -p 8090`
- Run the tests: `ctest --preset macos`. If Chrome is installed, they also operate the GUI in an invisible window.

On Linux use the preset `linux`, it needs GCC. On Windows use `windows`, it needs clang-cl and Ninja, which come with
Visual Studio. [build.yml](.github/workflows/build.yml) shows all steps for both. They also build OpenBLAS, so the first
build takes some minutes longer.

## Options

| Option | Meaning |
|---|---|
| `-p`, `--port <n>` | another TCP port, default 8080 |
| `-i`, `--input <file>` | start with a model from a `.json` or `.bem` file |
| `-o`, `--output <file>` | calculate once without GUI: `.json` for lines and measured values, `.dat` for a table of voltages |
| `-e`, `--export <file.bem>` | write the geometry as a `.bem` file |
| `-v`, `--version`, `-h`, `--help` | version, help |

## Operation

- **Supply** electrodes have a fixed voltage. **Probes** measure: as a point they do not influence the field,
  with any other shape they are a piece of metal that bends it. **Obstacles** conduct better or worse than
  the water, 0 insulates.
- Click an object to select it, drag it to move it, drag its round handles to change its shape. A click on
  the water selects the trough.
- An electrode that is dragged to a wall sticks to it and can be moved along all walls.
- For a *free shape*, the small dots add a corner and a double click on a corner removes it.
- Mouse wheel: zoom. Dragging the water moves the view.
- Ctrl+Z and Ctrl+Shift+Z undo and redo, Delete removes the selected object.
- Point the mouse at an equipotential line to see its voltage.
- *Voltages from* selects the electrode that all displayed voltages refer to, like the fixed lead of a voltmeter.

**Save** keeps everything in a `.json` file. `.bem` files contain only the geometry: point probes are lost and
curves become polygons.

## Source code

| Folder | Contents |
|---|---|
| `core/` | model, geometry, mesh, formulas, solver and evaluation, each calculation in a module of its own |
| `bem/` | reading and writing `.bem` and `.dat` files |
| `app/` | command line, web server, JSON format |
| `gui/` | the page, written in TypeScript without a framework |
| `tests/`, `gui/test/` | tests |

The method, all formulas and the file formats are described in [Implementation.md](Implementation.md) (German).

## Versions

Version numbers follow [Semantic Versioning](https://semver.org), starting with 0.5.0. Until 1.0.0, a new minor
version may change the command line or the file formats. Programs you build yourself call themselves `0.0.0-dev`.

## License

MIT, see [LICENSE](LICENSE). thBem uses [cxxopts](https://github.com/jarro2783/cxxopts),
[cpp-httplib](https://github.com/yhirose/cpp-httplib) and [JSON for Modern C++](https://github.com/nlohmann/json)
(all MIT). For Linux and Windows it uses [OpenBLAS](https://github.com/OpenMathLib/OpenBLAS) (BSD).

## Credits

Idea from [HBem](https://github.com/Hinderk/HBem) by Hinderk Buss, a solver for the same kind of problem. thBem is
a new implementation without source code from HBem, and it reads and writes HBem's `.bem` files.
