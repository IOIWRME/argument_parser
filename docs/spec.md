# argument_parser

A command line read by C++26 reflection: a struct whose nested structs are
the options, each saying what to do with its argument. No grammar, no
generated code -- the shell has already split the line into words, and
each word is a name and maybe a value.

```cpp
#include <argument_parser/argument_parser.hpp>

struct State { std::string out; double timeout = 0; bool stats = false; std::vector<std::string> files; };

struct Arguments {
	struct stats {
		static constexpr std::string_view description = "print the solver's counters";
		static void read (State& s) { s.stats = true; }                // --stats
	};
	struct solution_file {
		static constexpr std::string_view description = "where the solution goes";
		static void read (std::string_view path, State& s) { s.out = path; }   // --solution-file=PATH
	};
	struct timeout {
		static std::optional<std::string> read (double seconds, State& s)   // --timeout=5
		{ if(!(seconds > 0)) return "the timeout must be positive"; s.timeout = seconds; return std::nullopt; }
	};
	struct help {
		static constexpr char letter = 'h';                            // -h, --help
		static constexpr std::string_view description = "show this message";
		static argument_parser::Stop
		read ()
		{
			std::print("usage: solve [options] FILE...\n{}", argument_parser::usage<Arguments>());
			return argument_parser::stop;                              // the parse ends here
		}
	};
	struct positional {
		static constexpr std::string_view description = "a system to solve";
		static void read (std::string_view file, State& s) { s.files.emplace_back(file); }   // FILE
	};
};

int
main (int argc, char** argv)
{
	State s;
	auto r = argument_parser::parse_arguments<Arguments>(argc, argv, s);
	if(!r) {
		std::println(stderr, "{}", r.error().message);
		return 2;
	}
	if(r->stopped) return 0;   // --help
}
```

## 1. Options

Every nested class of the arguments struct is an option, except one named
`positional` (section 4). Anything else in it (functions, data, aliases) is
ignored.

An option is a description, never made: what it says is static. Its read
is a static member function, and its flag, letter and description static
constexpr data; a non-static one is a compile error (`--x: read must be
static`). So an option needn't be constructible, and nothing in it outlives
a read -- what a read changes is in its extras (section 3) or global.

| In the option's struct | Means | Default |
|---|---|---|
| `static constexpr std::string_view flag` | its name: `--flag` | the struct's name, `_` written `-`: `solution_file` is `--solution-file` |
| `static constexpr char letter` | also `-letter` | none |
| `static constexpr std::string_view description` | its line in usage() | empty |
| `static ... read (...)`, one or two overloads | what it does | required |

Two options with one name, or one letter, are a compile error, naming both.

## 2. The command line

| Written | Read as |
|---|---|
| `--name` | the option, no value |
| `--name=text` | the option, value `text` (everything after the first `=`, maybe empty) |
| `-l`, `-l=text` | the option whose letter is `l` (no bundling: `-ab` is an error) |
| `--` | the end of options: every later word is positional |
| `-`, or a word not starting with `-` | positional |

There is no `--name text` (value in the next word): the `=` must follow
the name.

The words are read in order, and each option's read is called as it is
met: an option given twice is read twice.

## 3. read

`parse_arguments<Arguments>(argc, argv, extras...)` passes `extras...` --
any number, any types, usually one State& -- to each read that takes
them; a read may take none (it edits global state).

What read's parameters say, with `E...` = the extras' types:

| read's parameters | The option |
|---|---|
| `(E...)` or `()` | takes no value |
| `(V, E...)` or `(V)` | takes a value |
| both a valued and an unvalued read | takes a value or not (`--pave`, `--pave=x,y`) |

`V`, the value, is `std::string_view` (the text, viewing argv), `std::string`,
or an arithmetic type other than `bool` and the character types: the text
is converted with `std::from_chars`, and text that isn't all one number is
an error (`--timeout: 'abc' is not a number`; `nan` and `inf` aren't either),
as is one V can't hold (`--timeout: '99999999999' is out of range`).

What read returns says whether it can refuse:

| Returns | Refuses with |
|---|---|
| `void` | -- (it can't) |
| `bool` | `false`: the error is `--name: 'text' refused` |
| `std::optional<std::string>` | a message: the error is `--name: message`; `std::nullopt` takes it |
| `argument_parser::Stop` | -- (it ends the parse: section 5) |

Nothing else: what a read gives back goes nowhere but the parse, so it
says only whether the argument was taken.

A read that fits none of these is a compile error, naming the option.

## 4. Positional arguments

A nested struct named `positional` gets each positional word, read as an
option's value (its read takes `(V, E...)` or `(V)`). Without one, a
positional word is an error.

## 5. Errors

`parse_arguments` returns `std::expected<Parsed, Argument_Error>`. It stops
at the first error, or where a read returns `argument_parser::stop` -- a
--help that has printed usage(): then the result is a `Parsed` with
`stopped` true and the argv's `index`, the words after it not read.

```cpp
struct Parsed {
	bool stopped = false;
	int index = 0;         // which argv stopped it
	std::vector<std::string_view> verbs;   // the verbs chosen, outermost first (section 7)
};
```

An error:

```cpp
struct Argument_Error {
	std::string message;   // "--a needs a value (--a=TEXT)"
	int index;             // which argv
};
```

- an unknown option, `--name` or `-l`;
- a value given to an option without a valued read, or none to one without
  an unvalued read;
- a value that isn't a number, or one out of its range, for an arithmetic V;
- a read that refuses: `--name: 'text' refused`, or `--name: ` and its message;
- a positional word with no `positional` struct;
- a word that isn't one of the verbs, where there are verbs
  (`unknown verb 'pull' (remote, push-all or fetch)`).

An error in a verb's options begins with the verbs: `remote add: --url needs
a value (--url=ADDRESS)`. A verb whose own read refuses is named as chosen:
`remote add refused`.

## 6. usage

`usage<Arguments>()` is the options' lines, one per option, in the order
they are declared, then the positional argument's, aligned:

```
  --stats                 print the solver's counters
  --solution-file=PATH    where the solution goes
  --timeout=SECONDS
  -h, --help              show this message
  FILE                    a system to solve
```

The value's name is read's parameter's name in capitals (`path` is `PATH`),
VALUE if it has none; `--pave[=VARS]` for an optional value. Where there
are verbs, an empty line and then a line for each, with its description:

```
  --verbose

  remote       manage the remotes
  push-all     send every branch
```

A verb's container has a usage of its own: `usage<Arguments::verbs::remote>()`.

A help option is one the arguments struct declares, as above: usage() can
be called from a read, since a member function's body sees the enclosing
struct complete. What it prints around usage() -- a usage line, a
paragraph -- is its own. (Its description is `description`, not `help`:
a struct named `help` can't have a member named `help`.)

## 7. Verbs

`prog remote add --url=X origin`. A container struct (the arguments struct,
or a verb's) may have a nested struct named `verbs`; each of its nested
classes is a verb, a container read as the arguments struct is: its options,
its `positional`, its own `verbs`.

| In the verb's struct | Means | Default |
|---|---|---|
| `static constexpr std::string_view name` | its word | the struct's name, `_` written `-` |
| `static constexpr std::string_view description` | its line in usage() | empty |
| `static ... read (...)` | called when it is chosen: as an option's that takes no value (section 3), so it may refuse or stop | none |
| nested classes | its options, `positional` and `verbs` | none |

- In a container with verbs, the first word that isn't an option (as
  section 2 says, `--` included) is the verb; any other is an error. The
  options before it are the container's, those after it the verb's, and the
  rest of the words are the verb's to read.
- `Parsed::verbs` is the verbs chosen, outermost first; empty when none was
  given, which is no error: the program says what it needs.
- A container can't have both `verbs` and `positional` (a word would be
  either), nor an empty `verbs`; two verbs of one name, a verb's read that
  takes a value, and a name starting with `-` or holding `=` are compile
  errors too. Each verb is checked as the arguments struct is.
