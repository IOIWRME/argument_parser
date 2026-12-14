# argument_parser

A header-only C++26 library that reads a program's command line using static
reflection (P2996, GCC 16 with `-std=c++26 -freflection`). You describe the
options as a struct holding one nested struct per option. Each nested struct
has a static `read`, and the parameters of that `read` decide whether the
option takes a value (`--name`, `--name=value`, `-l`) and what type the value
is (string or number). Its return type decides whether the option can refuse
a value (`bool`, `std::optional<std::string>`) or end the parse (`Stop`, for
`--help`). There is no grammar and no generated code.

`parse_arguments<Arguments>(argc, argv, extras...)` returns
`std::expected<Parsed, Argument_Error>`, and `usage<Arguments>()` builds aligned
help text from each option's `description`. If a struct is malformed, the
compiler reports it with a `static_assert` that names the option.

Install with `make install` (copies the header to `~/.local/include/argument_parser/`).
Test with `make test`; `make check` confirms the header compiles on its own.

## Source files

| File | Purpose |
|---|---|
| `inc/argument_parser.hpp` | The whole library. It finds each option's nested class by reflection, works out the shape of each `read` (no value, a value, or both), checks the struct once with clear `static_assert`s, then parses argv in order and produces `usage()`. Defines `Argument_Error`, `Parsed`, `Stop`/`stop` |
| `test_src/parse_test.cpp` | Tests every case of `parse_arguments` and `usage`: names, letters, values, optional values, numbers, refusals, `--help` stopping the parse, positionals, `--`, and options that take no extras. Prints `all ok` |
| `docs/spec.md` | The full specification: command-line syntax, how an option is described, the rules for `read`'s parameters and return types, errors and usage text |
| `README.md` | Overview, install instructions and a quick reference |
| `makefile` | From the `cpp_head` template: `install`/`uninstall`, `test`, `check` |
| `LICENSE` | MIT |
