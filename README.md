# argument_parser

A header-only C++26 library that reads a program's command line using static reflection (P2996). You describe the options as a struct with one nested struct per option, and each option's `read` says what to do with its argument. There is no grammar and no generated code: the shell has already split the command line into words, and each word is a name and maybe a value.

```cpp
struct Arguments {
	struct stats {
		static constexpr std::string_view description = "print the solver's counters";
		static void read (State& s) { s.stats = true; }                          // --stats
	};
	struct solution_file {
		static constexpr std::string_view description = "where the solution goes";
		static void read (std::string_view path, State& s) { s.out = path; }     // --solution-file=PATH
	};
	struct positional {
		static void read (std::string_view file, State& s) { s.files.emplace_back(file); }   // FILE
	};
};

State s;
auto r = argument_parser::parse_arguments<Arguments>(argc, argv, s);
```

The full rules are in [docs/spec.md](docs/spec.md).

## Requirements

- A compiler with C++26 static reflection (P2996), such as GCC with `-freflection`.
- Developed against GCC 16 with `-std=c++26 -freflection`. Other compilers and versions are untested.

## Installing

It is header-only. Either copy the header or install it:

```sh
make install                      # copies the header to ~/.local/include/argument_parser/
make install PREFIX=/usr/local    # or choose another prefix (may need sudo)
make uninstall                    # removes it again
```

`DESTDIR` is honored for packaging. Then add the include directory to your compiler flags (`-I ~/.local/include`) and write:

```cpp
#include <argument_parser/argument_parser.hpp>
```

Everything lives in the `argument_parser` namespace.

## The command line

| Written | Read as |
|---|---|
| `--name` | the option, no value |
| `--name=text` | the option, with the value `text` (the `=` goes right after the name) |
| `-l`, `-l=text` | the option whose letter is `l` (no bundling: `-ab` is an error) |
| `--` | the end of options: every later word is positional |
| `-`, or a word not starting with `-` | positional |

Words are read in order, and each option's `read` is called as soon as the option is met.

## Describing an option

An option is a description that is never constructed, so everything in it is static:

| Member | Means | Default |
|---|---|---|
| `static constexpr std::string_view flag` | the option's name, `--flag` | the struct's name with `_` written as `-` (`solution_file` is `--solution-file`) |
| `static constexpr char letter` | also `-letter` | none |
| `static constexpr std::string_view description` | its line in `usage()` | empty |
| `static ... read (...)`, one or two overloads | what the option does | required |

A nested struct named `positional` receives each positional word.

### Verbs

`prog remote add --url=X origin`: a nested struct named `verbs` holds a
container struct for each verb, read as the outer one is, so verbs nest. The
options before the verb are the outer struct's, those after it the verb's;
`Parsed::verbs` says which were chosen (`{"remote", "add"}`). A verb's name is
its struct's (`push_all` is `push-all`) or its `name`; it may have a
`description` and a `read` that takes no value, called when it is chosen.

```cpp
struct Arguments {
	struct verbose { static void read (State& s) { s.verbose = true; } };
	struct verbs {
		struct remote {
			static constexpr std::string_view description = "manage the remotes";
			struct verbs {
				struct add {
					struct url { static void read (std::string_view address, State& s) { s.url = address; } };
					struct positional { static void read (std::string_view name, State& s) { s.name = name; } };
				};
			};
		};
	};
};
```

`usage<Arguments>()` lists the verbs after the options; a verb's own `--help`
prints `usage<Arguments::verbs::remote::verbs::add>()`. See
[the spec](docs/spec.md#7-verbs).

### What `read` takes

`parse_arguments<Arguments>(argc, argv, extras...)` passes `extras...` (usually a `State&`) to each `read` that takes them. A `read` may also take none, if it only changes global state.

| `read`'s parameters | The option |
|---|---|
| `(extras...)` or `()` | takes no value |
| `(V, extras...)` or `(V)` | takes a value |
| both forms | takes a value or not (`--pave`, `--pave=x,y`) |

The value `V` is a `std::string_view`, a `std::string`, or a number. A number is converted with `std::from_chars`, and text that isn't a number is an error.

### What `read` returns

| Returns | Means |
|---|---|
| `void` | it can't refuse |
| `bool` | `false` refuses: `--name: 'text' refused` |
| `std::optional<std::string>` | a message refuses, as `--name: message`; `std::nullopt` takes the argument |
| `argument_parser::Stop` | the parse ends here without an error (a `--help`) |

## Results and errors

`parse_arguments` returns `std::expected<Parsed, Argument_Error>`. It stops at the first error: an unknown option, a value the option doesn't take or a missing one, text that isn't a number, a refusal, or a positional word when there is no `positional` struct. `Argument_Error` holds the `message` and the `index` of the argv it was found at.

If a `read` returned `argument_parser::stop`, the result is a `Parsed` whose `stopped` is true, and the words after it are not read.

## Usage and help

`usage<Arguments>()` returns one aligned line per option, then the positional argument's:

```
  --stats                 print the solver's counters
  --solution-file=PATH    where the solution goes
  -h, --help              show this message
  FILE                    a system to solve
```

A value's name is `read`'s parameter name in capitals (`path` is `PATH`).

There is no built-in help flag. You declare one, print whatever you like around `usage()`, and stop. A member function's body sees the enclosing struct complete, so it can call `usage<Arguments>()`:

```cpp
struct help {
	static constexpr char letter = 'h';
	static constexpr std::string_view description = "show this message";
	static argument_parser::Stop
	read ()
	{
		std::print("usage: solve [options] FILE...\n{}", argument_parser::usage<Arguments>());
		return argument_parser::stop;
	}
};
```

and `main` returns 0 when `r->stopped`.

## Error messages

A struct that doesn't describe options this way is reported with a `static_assert` that names the option, for example:

```
static assertion failed: argument_parser: --x: read must be static (an option is never made)
static assertion failed: argument_parser: two options are named '--x'
static assertion failed: argument_parser: Arguments: verbs and a positional, where a word would be either
```

## Building the tests

```sh
make test                  # test_bin/parse_test-debug
make test BUILD=release    # test_bin/parse_test
make check                 # the header compiles on its own
```

`parse_test` prints `all ok` on success and exits non-zero otherwise.

## License

Released under the [MIT License](LICENSE).

## Documentation

- [docs/GUIDE.md](docs/GUIDE.md): every file in the project, and what it is for.
- [docs/ROADMAP.md](docs/ROADMAP.md): where the project is, where it is going, and open questions.
- [docs/spec.md](docs/spec.md): the full specification: the command line, how options are described, errors and usage text.
