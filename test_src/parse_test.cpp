// parse_arguments and usage (docs/spec.md), every case: names, letters,
// values, optional values, numbers, refusals, stopping (--help), positionals,
// --, no extras.
//
//   make test && test_bin/parse_test-debug
#include <expected>
#include <format>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include "argument_parser.hpp"

namespace {

struct State {
	bool stats = false;
	std::string out;
	double timeout = 0;
	unsigned depth = 0;
	bool pave = false;
	std::string pave_vars;
	std::vector<std::string> files;
	int onces = 0;
	std::string usage;
};

int global_count = 0;   // edited by an option that takes no State

struct Arguments {
	struct stats {
		static constexpr std::string_view description = "print the counters";
		static void read (State& s) { s.stats = true; }
	};
	struct solution_file {
		static constexpr std::string_view description = "where the solution goes";
		static void read (std::string_view path, State& s) { s.out = path; }
	};
	struct timeout {
		static bool
		read (double seconds, State& s)
		{
			if(!(seconds > 0)) return false;
			s.timeout = seconds;
			return true;
		}
	};
	struct depth {
		static constexpr char letter = 'd';
		static std::optional<std::string>
		read (unsigned const& levels, State& s)
		{
			if(levels > 20) return std::format("{} is more than 20 levels", levels);
			s.depth = levels;
			return std::nullopt;
		}
	};
	struct pave {
		static void read (State& s) { s.pave = true; }
		static void read (std::string_view vars, State& s) { s.pave = true; s.pave_vars = vars; }
	};
	struct count {
		static constexpr std::string_view flag = "count-me";
		static void read () { ++global_count; }    // no State
	};
	struct once {
		static constexpr char letter = 'o';
		static bool read (State& s) { ++s.onces; return s.onces < 2; }
	};
	struct help {
		static constexpr char letter = 'h';
		static constexpr std::string_view description = "show this message";
		static argument_parser::Stop
		read (State& s)
		{
			s.usage = "usage: prog [options] FILE...\n" + argument_parser::usage<Arguments>();
			return argument_parser::stop;
		}
	};
	struct positional {
		static constexpr std::string_view description = "a file to solve";
		static void read (std::string_view file, State& s) { s.files.emplace_back(file); }
	};
	using not_an_option = int;   // ignored
	static void helper ();       // ignored
};

// Only extras-free reads, and no positional struct.
struct Bare {
	struct verbose { static void read () { ++global_count; } };
	struct level { static void read (int n) { global_count = n; } };
	struct quiet { quiet () = delete; static void read () { global_count = -1; } };   // never made
};

int failures = 0;
void check (bool ok, std::string const& what) { if(!ok) { ++failures; std::println("FAIL {}", what); } }

std::expected<argument_parser::Parsed, argument_parser::Argument_Error>
run (State& s, std::vector<char const*> words)
{
	words.insert(words.begin(), "prog");
	return argument_parser::parse_arguments<Arguments>(int(words.size()), words.data(), s);
}
std::string
error_of (std::vector<char const*> words)
{
	State s;
	auto r = run(s, std::move(words));
	return r ? std::string("(no error)") : r.error().message;
}
void
error_is (std::vector<char const*> words, std::string const& expected)
{
	auto got = error_of(words);
	check(got == expected, std::format("error '{}', expected '{}'", got, expected));
}

} // namespace

int
main ()
{
	{
		State s;
		auto r = run(s, {"--stats", "--solution-file=a b.sol", "in.sys", "--timeout=2.5", "-d=7", "--pave", "--count-me", "two.sys",
				"--", "--three.sys", "-"});
		check(r.has_value() && !r->stopped, "a full command line is read");
		check(s.stats, "--stats");
		check(s.out == "a b.sol", "--solution-file=TEXT");
		check(s.timeout == 2.5, "--timeout=NUMBER, converted");
		check(s.depth == 7, "-d=7: a letter, a value");
		check(s.pave && s.pave_vars.empty(), "--pave: an optional value, absent");
		check(global_count == 1, "--count-me: a read without State, the flag's own name");
		check(s.files == std::vector<std::string>{"in.sys", "two.sys", "--three.sys", "-"}, "positionals, in order; -- ends options; - is one");
	}
	{
		State s;
		check(run(s, {"--pave=x,y", "--solution-file=", "--depth=3"}).has_value() && s.pave_vars == "x,y" && s.out.empty() && s.depth == 3,
				"--pave=x,y (optional value, given); an empty value; --depth by name");
	}
	{
		State s;
		check(run(s, {"-o"}).has_value() && s.onces == 1, "-o");
	}
	{
		State s;
		auto r = run(s, {"--stats", "-h", "--bogus", "--pave"});
		check(r && r->stopped && r->index == 2, "-h stops the parse, without an error; its index");
		check(s.stats && !s.pave, "what came before it is read, nothing after");
		check(s.usage.starts_with("usage: prog [options] FILE...\n  --stats"), "help wrote its own line, then usage():\n" + s.usage);
	}

	error_is({"--nope"}, "unknown option '--nope'");
	error_is({"-x"}, "unknown option '-x'");
	error_is({"-hd"}, "'-hd': one letter goes after '-' (--name for a name)");
	error_is({"--stats=yes"}, "--stats takes no value");
	error_is({"--solution-file"}, "--solution-file needs a value (--solution-file=PATH)");
	error_is({"--timeout=abc"}, "--timeout: 'abc' is not a number");
	error_is({"--timeout=2s"}, "--timeout: '2s' is not a number");
	error_is({"--timeout=-1"}, "--timeout: '-1' refused");
	error_is({"--depth=99"}, "--depth: 99 is more than 20 levels");
	error_is({"-d=-1"}, "-d: '-1' is not a number");
	error_is({"-o", "-o"}, "-o refused");
	{
		State s;
		auto r = run(s, {"--stats", "--nope", "--pave"});
		check(!r && r.error().index == 2 && !s.pave, "stops at the first error; its index");
	}
	{
		std::vector<char const*> w{"prog", "--verbose", "--level=4"};
		global_count = 0;
		auto r = argument_parser::parse_arguments<Bare>(int(w.size()), w.data());
		check(r.has_value() && global_count == 4, "no extras at all");
		std::vector<char const*> q{"prog", "--quiet"};
		check(argument_parser::parse_arguments<Bare>(int(q.size()), q.data()) && global_count == -1, "an option that can't be made: it never is");
		std::vector<char const*> p{"prog", "file"};
		auto e = argument_parser::parse_arguments<Bare>(int(p.size()), p.data());
		check(!e && e.error().message == "unexpected argument 'file'", "a positional without a positional struct");
	}

	std::string u = argument_parser::usage<Arguments>();
	std::string expected =
		"  --stats                 print the counters\n"
		"  --solution-file=PATH    where the solution goes\n"
		"  --timeout=SECONDS\n"
		"  -d, --depth=LEVELS\n"
		"  --pave[=VARS]\n"
		"  --count-me\n"
		"  -o, --once\n"
		"  -h, --help              show this message\n"
		"  FILE                    a file to solve\n";
	check(u == expected, "usage:\n" + u);

	std::println("{}", failures ? std::format("{} FAILED", failures) : std::string("all ok"));
	return failures ? 1 : 0;
}
