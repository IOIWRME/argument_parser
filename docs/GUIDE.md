# argument_parser: the files

What each file is for. The overview is in the [README](../README.md); where the
project is going, in the [ROADMAP](ROADMAP.md).

## Source files

| File | Purpose |
|---|---|
| [`inc/argument_parser.hpp`](../inc/argument_parser.hpp) | The whole library. It finds each option's nested class by reflection, works out the shape of each `read` (no value, a value, or both), checks the struct once with clear `static_assert`s, then parses argv in order and produces `usage()`. Defines `Argument_Error`, `Parsed`, `Stop`/`stop` |
| [`test_src/parse_test.cpp`](../test_src/parse_test.cpp) | Tests every case of `parse_arguments` and `usage`: names, letters, values, optional values, numbers, refusals, `--help` stopping the parse, positionals, `--`, options that take no extras; verbs, nested, with their own options, positionals, reads and `--help`, their errors and usage, and the structs that can't have them. Prints `all ok` |
| [`docs/spec.md`](../docs/spec.md) | The full specification: command-line syntax, how an option is described, the rules for `read`'s parameters and return types, errors and usage text |
| [`README.md`](../README.md) | Overview, install instructions and a quick reference |
| `docs/GUIDE.md`, `docs/ROADMAP.md` | This list, and the roadmap |
| [`makefile`](../makefile) | From the `cpp_head` template: `install`/`uninstall`, `test`, `check` |
| [`.gitignore`](../.gitignore) | Build output kept out of git |
| [`LICENSE`](../LICENSE) | MIT |
