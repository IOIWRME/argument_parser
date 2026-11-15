#pragma once
// argument_parser: a command line read by reflection (docs/spec.md).
//
//   struct Arguments {
//       struct stats { void read (State& s) { s.stats = true; } };                  // --stats
//       struct out { void read (std::string_view path, State& s) { s.out = path; } }; // --out=PATH
//       struct positional { void read (std::string_view file, State& s) { ... } };  // FILE
//   };
//   auto r = argument_parser::parse_arguments<Arguments>(argc, argv, state);
//   if(!r) { std::println(stderr, "{}", r.error().message); return 2; }
//
// Each nested class of the arguments struct is an option -- a description,
// never made: its read and its flag, letter and description are static; what its read
// takes says whether the option takes a value (docs/spec.md 3), what read
// returns whether it can refuse, or ends the parse (argument_parser::stop:
// a --help that has printed usage()). A struct that doesn't describe options
// this way is a compile error naming the option.

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <expected>
#include <meta>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace argument_parser {

// The first error on the command line: what, and which argv.
struct Argument_Error {
	std::string message;
	int index = 0;
};
// What a read returns to end the parse there, without an error (a --help).
struct Stop {};
inline constexpr Stop stop;
// A parse that had no error: whether a read stopped it, and at which argv.
struct Parsed {
	bool stopped = false;
	int index = 0;
};

namespace detail {

using namespace std::meta;

template<typename... Parts>
[[noreturn]] consteval void
fail (Parts const&... parts)
{
	std::string s = "argument_parser: ";
	((s += std::string_view(parts)), ...);
	throw std::define_static_string(s);
}
template<typename F>
consteval std::string_view
validation_message (F&& f)
{
	try {
		f();
	} catch (char const* msg) {
		return msg;
	} catch (std::meta::exception const& e) {
		return std::define_static_string(std::string_view(e.what()));
	}
	return {};
}

// ---- what an option's struct says ----

// The nested classes of `args`: its options, and `positional`.
consteval std::vector<info>
classes_of (info args)
{
	std::vector<info> v;
	for(info m : members_of(args, access_context::unchecked()))
		if(is_type(m) && !is_type_alias(m) && is_class_type(m) && has_identifier(m)) v.push_back(m);
	return v;
}
consteval std::vector<info>
options_of (info args)
{
	std::vector<info> v;
	for(info m : classes_of(args))
		if(identifier_of(m) != "positional") v.push_back(m);
	return v;
}
consteval info
positional_of (info args)
{
	for(info m : classes_of(args))
		if(identifier_of(m) == "positional") return m;
	return info{};
}

template<typename T>
consteval std::string_view
name_of ()
{
	if constexpr(requires { T::flag; }) {
		return std::define_static_string(std::string_view(T::flag));
	} else {
		std::string s(identifier_of(^^T));
		for(char& c : s)
			if(c == '_') c = '-';
		return std::define_static_string(s);
	}
}
template<typename T>
consteval char
letter_of ()
{
	if constexpr(requires { T::letter; }) return char(T::letter);
	else return 0;
}
template<typename T>
consteval std::string_view
description_of ()
{
	if constexpr(requires { T::description; }) return std::define_static_string(std::string_view(T::description));
	else return {};
}

// A value read takes: std::string_view, std::string, or a number, given by
// value or const& (a non-const reference is an extra, not the value).
consteval bool
is_value_type (info t)
{
	if(is_rvalue_reference_type(t)) return false;
	if(is_lvalue_reference_type(t) && !is_const(remove_reference(t))) return false;
	info u = dealias(remove_cvref(t));
	if(u == dealias(^^std::string_view) || u == dealias(^^std::string)) return true;
	for(info c : {^^bool, ^^char, ^^signed char, ^^unsigned char, ^^wchar_t, ^^char8_t, ^^char16_t, ^^char32_t})
		if(u == c) return false;
	return is_arithmetic_type(u);
}
consteval bool
is_specialization (info t, info tmpl)
{
	t = dealias(remove_cvref(t));
	return has_template_arguments(t) && template_of(t) == tmpl;
}

// How read is called: 0 no such read, 1 alone, 2 with the extras.
struct Shape {
	int valued = 0;
	std::size_t valued_extras = 0;
	int flag = 0;
	std::size_t flag_extras = 0;
	info value_type{};
	std::string_view value_name;
};
consteval Shape
shape_of (info t, std::string_view shown)
{
	Shape s;
	bool any = false;
	for(info m : members_of(t, access_context::unchecked())) {
		if(!is_function(m) || !has_identifier(m) || identifier_of(m) != "read") continue;
		any = true;
		if(!is_static_member(m)) fail(shown, ": read must be static (an option is never made)");
		auto ps = parameters_of(m);
		info r = return_type_of(m);
		info rr = dealias(remove_cv(r));
		if(!(is_void_type(r) || rr == ^^bool || rr == ^^Stop || rr == dealias(^^std::optional<std::string>)))
			fail(shown, ": read returns ", display_string_of(r),
					"; it may return void (it can't refuse), bool (false refuses), std::optional<std::string> (a message refuses) or argument_parser::Stop");
		if(!ps.empty() && is_value_type(type_of(ps[0]))) {
			if(s.valued) fail(shown, ": two reads take a value");
			s.valued = ps.size() == 1 ? 1 : 2;
			s.valued_extras = ps.size() - 1;
			s.value_type = dealias(remove_cvref(type_of(ps[0])));
			std::string n = has_identifier(ps[0]) ? std::string(identifier_of(ps[0])) : std::string("value");
			for(char& c : n) c = (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
			s.value_name = std::define_static_string(n);
		} else {
			if(s.flag) fail(shown, ": two reads take no value");
			s.flag = ps.empty() ? 1 : 2;
			s.flag_extras = ps.size();
		}
	}
	if(!any) fail(shown, " (", display_string_of(t), ") has no read");
	return s;
}

constexpr std::size_t any_extras = std::size_t(-1);
consteval std::string_view
count_text (std::size_t n)
{
	std::string t;
	do {
		t.insert(t.begin(), char('0' + n % 10));
		n /= 10;
	} while(n);
	return std::define_static_string(t);
}

// Everything the struct must be, checked once: the names, the letters, each
// read's shape, and -- given how many extras parse_arguments has -- that each
// read takes them all or none.
template<typename A, std::size_t N>
consteval void
validate ()
{
	std::vector<std::string_view> names;
	std::vector<char> letters;
	auto counts = [](std::string_view shown, Shape const& s) {
		if(N == any_extras) return;
		if(s.valued == 2 && s.valued_extras != N)
			fail(shown, ": read takes a value and ", count_text(s.valued_extras), " more arguments; parse_arguments was given ",
					count_text(N), N == 1 ? " extra" : " extras", " (it takes all of them or none)");
		if(s.flag == 2 && s.flag_extras != N)
			fail(shown, ": read takes ", count_text(s.flag_extras), " arguments; parse_arguments was given ",
					count_text(N), N == 1 ? " extra" : " extras", " (it takes all of them or none)");
	};
	auto statics = [](info t) {
		for(info m : members_of(t, access_context::unchecked()))
			if(is_nonstatic_data_member(m) && has_identifier(m))
				for(std::string_view n : {"flag", "letter", "description"})
					if(identifier_of(m) == n)
						fail(display_string_of(t), ": ", n, " must be static constexpr (an option is never made)");
	};
	template for(constexpr info o : std::define_static_array(options_of(^^A))) {
		using T = typename [: o :];
		statics(o);
		std::string shown = "--" + std::string(name_of<T>());
		if(name_of<T>().empty() || name_of<T>().contains('=') || name_of<T>().starts_with('-'))
			fail(display_string_of(o), ": the name '", name_of<T>(), "' isn't one an option can have");
		for(auto n : names)
			if(n == name_of<T>()) fail("two options are named '", shown, "'");
		names.push_back(name_of<T>());
		if(char l = letter_of<T>()) {
			for(char k : letters)
				if(k == l) fail("two options have the letter '-", std::string_view(&l, 1), "'");
			if(l == '-' || l == '=') fail(shown, ": '", std::string_view(&l, 1), "' can't be a letter");
			letters.push_back(l);
		}
		counts(shown, shape_of(o, shown));
	}
	if constexpr(positional_of(^^A) != info{}) {
		statics(positional_of(^^A));
		Shape s = shape_of(positional_of(^^A), "positional");
		if(!s.valued) fail("positional: its read takes no value; it must take the argument");
		if(s.flag) fail("positional: a read that takes no value is never called");
		counts("positional", s);
	}
}
template<typename A, std::size_t N>
constexpr std::string_view check_message = validation_message([] { validate<A, N>(); });

// ---- reading ----

template<typename V>
std::optional<V>
convert (std::string_view t)
{
	if constexpr(std::is_same_v<V, std::string_view>) {
		return t;
	} else if constexpr(std::is_same_v<V, std::string>) {
		return std::string(t);
	} else {
		V v{};
		auto [p, ec] = std::from_chars(t.data(), t.data() + t.size(), v);
		if(t.empty() || ec != std::errc{} || p != t.data() + t.size()) return std::nullopt;
		return v;
	}
}

// What read said: took it, stop here, or refused (why: "" for no reason).
struct Said {
	enum { took, stopped, refused } what = took;
	std::string why;
};
template<typename F>
Said
outcome (F&& f)
{
	using R = std::remove_cvref_t<decltype(f())>;
	if constexpr(std::is_void_v<R>) {
		f();
		return {};
	} else if constexpr(std::is_same_v<R, Stop>) {
		f();
		return {Said::stopped, {}};
	} else if constexpr(std::is_same_v<R, bool>) {
		if(f()) return {};
		return {Said::refused, {}};
	} else {
		static_assert(std::is_same_v<R, std::optional<std::string>>);
		auto why = f();
		if(!why) return {};
		return {Said::refused, std::move(*why)};
	}
}

inline std::string
quoted (std::string_view t)
{
	return "'" + std::string(t) + "'";
}

// One option (or the positional argument), as written: `shown` is how the
// errors name it. What read said, a refusal's `why` the whole message.
template<typename T, typename... E>
Said
read_one (std::string_view shown, bool positional, bool has_value, std::string_view text, E&... extras)
{
	static constexpr Shape s = shape_of(^^T, "");
	static constexpr std::string_view value_name = s.value_name;
	std::string who = positional ? "argument " + quoted(text) : std::string(shown);
	auto message = [&](Said said, bool valued) {
		if(said.what != Said::refused) return said;
		if(!said.why.empty()) said.why = who + ": " + said.why;
		else if(valued && !positional) said.why = who + ": " + quoted(text) + " refused";
		else said.why = who + " refused";
		return said;
	};
	if(has_value) {
		if constexpr(s.valued == 0) {
			return {Said::refused, who + " takes no value"};
		} else {
			using V = typename [: s.value_type :];
			auto v = convert<V>(text);
			if(!v) return {Said::refused, positional ? who + " is not a number" : who + ": " + quoted(text) + " is not a number"};
			if constexpr(s.valued == 2) return message(outcome([&] { return T::read(*v, extras...); }), true);
			else return message(outcome([&] { return T::read(*v); }), true);
		}
	} else {
		if constexpr(s.flag == 0) {
			return {Said::refused, who + " needs a value (" + who + "=" + std::string(value_name) + ")"};
		} else {
			if constexpr(s.flag == 2) return message(outcome([&] { return T::read(extras...); }), false);
			else return message(outcome([&] { return T::read(); }), false);
		}
	}
}

} // namespace detail

// Reads argv[1 .. argc) in order (docs/spec.md 2), calling each option's
// read as it is met; `extras` go to each read that takes them. Stops at the
// first error, or where a read returns argument_parser::stop.
template<typename A, typename... E>
std::expected<Parsed, Argument_Error>
parse_arguments (int argc, char const* const* argv, E&... extras)
{
	static_assert(detail::check_message<A, sizeof...(E)>.empty(), detail::check_message<A, sizeof...(E)>);
	if constexpr(detail::check_message<A, sizeof...(E)>.empty()) {
		bool options_over = false;
		for(int i = 1; i < argc; ++i) {
			std::string_view w = argv[i];
			auto error = [&](std::string m) { return std::unexpected(Argument_Error{std::move(m), i}); };
			auto stopped = Parsed{true, i};
			if(!options_over && w == "--") {
				options_over = true;
				continue;
			}
			if(options_over || w == "-" || !w.starts_with('-')) {
				if constexpr(constexpr auto p = detail::positional_of(^^A); p != std::meta::info{}) {
					auto said = detail::read_one<typename [: p :]>("", true, true, w, extras...);
					if(said.what == detail::Said::refused) return error(std::move(said.why));
					if(said.what == detail::Said::stopped) return stopped;
				} else {
					return error("unexpected argument " + detail::quoted(w));
				}
				continue;
			}
			// --name[=text], -l[=text]
			bool long_form = w.starts_with("--");
			std::string_view body = w.substr(long_form ? 2 : 1);
			auto eq = body.find('=');
			std::string_view name = body.substr(0, eq);
			bool has_value = eq != std::string_view::npos;
			std::string_view text = has_value ? body.substr(eq + 1) : std::string_view();
			std::string_view shown = w.substr(0, (long_form ? 2 : 1) + name.size());
			if(!long_form && name.size() != 1) return error(detail::quoted(shown) + ": one letter goes after '-' (--name for a name)");
			bool found = false;
			detail::Said said;
			template for(constexpr std::meta::info o : std::define_static_array(detail::options_of(^^A))) {
				using T = typename [: o :];
				if(!found && (long_form ? name == detail::name_of<T>() : name[0] == detail::letter_of<T>())) {
					found = true;
					said = detail::read_one<T>(shown, false, has_value, text, extras...);
				}
			}
			if(!found) return error("unknown option " + detail::quoted(shown));
			if(said.what == detail::Said::refused) return error(std::move(said.why));
			if(said.what == detail::Said::stopped) return stopped;
		}
	}
	return Parsed{};
}
template<typename A, typename... E>
std::expected<Parsed, Argument_Error>
parse_arguments (int argc, char** argv, E&... extras)
{
	return parse_arguments<A>(argc, const_cast<char const* const*>(argv), extras...);
}

// The options, one line each, in the order they are declared, then the
// positional argument (docs/spec.md 6).
template<typename A>
std::string
usage ()
{
	static_assert(detail::check_message<A, detail::any_extras>.empty(), detail::check_message<A, detail::any_extras>);
	std::vector<std::pair<std::string, std::string_view>> lines;
	if constexpr(detail::check_message<A, detail::any_extras>.empty()) {
		template for(constexpr std::meta::info o : std::define_static_array(detail::options_of(^^A))) {
			using T = typename [: o :];
			static constexpr detail::Shape s = detail::shape_of(o, "");
			static constexpr std::string_view value_name = s.value_name;
			std::string left = "  ";
			if constexpr(constexpr char l = detail::letter_of<T>(); l != 0) left += std::string("-") + l + ", ";
			left += "--" + std::string(detail::name_of<T>());
			if constexpr(s.valued && s.flag) left += "[=" + std::string(value_name) + "]";
			else if constexpr(s.valued) left += "=" + std::string(value_name);
			lines.push_back({std::move(left), detail::description_of<T>()});
		}
		if constexpr(constexpr auto p = detail::positional_of(^^A); p != std::meta::info{}) {
			static constexpr detail::Shape s = detail::shape_of(p, "");
			static constexpr std::string_view value_name = s.value_name;
			lines.push_back({"  " + std::string(value_name), detail::description_of<typename [: p :]>()});
		}
	}
	std::size_t width = 0;
	for(auto const& [l, h] : lines) width = std::max(width, l.size());
	std::string out;
	for(auto const& [l, h] : lines) {
		out += l;
		if(!h.empty()) out += std::string(width - l.size() + 4, ' ') + std::string(h);
		out += '\n';
	}
	return out;
}

} // namespace argument_parser
