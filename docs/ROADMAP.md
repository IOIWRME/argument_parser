# argument_parser: roadmap

## Where it is

Done and in wide use: almost every C++ program in `~/.local/src` reads its
command line with it, from [parse_gen](../../parse_gen/README.md) and
[cpp_fork](../../cpp_fork/README.md) to the desktop's
[wp_server](../../wp_server/README.md) and [wp_wm](../../wp_wm/README.md).
The rules are in the [specification](spec.md).

## Where it is going

Besides what its users ask for:

- **A port to [cpp_fork](../../cpp_fork/README.md)** (noted 2026-12-21).

## Done

- **2026-12-25: fixes from a review**: a number too large says it is out of
  range, not that it isn't a number; `nan` and `inf` are refused; a nested
  verb's refusal no longer names its verbs twice.
- **2026-12-21: verbs** (`prog remote add --url=X origin`): a nested `verbs`
  struct of container structs, each read as the outer one is, so they nest;
  `Parsed::verbs` says which were chosen, and `usage()` lists them
  ([spec](spec.md#7-verbs)).

## Open questions

None recorded.

## Answered questions

- Its reflection needs GCC 16's `-freflection`: keep it GCC-only until other
  compilers catch up? *2026-12-21:* GCC-only, and later ported to cpp_fork.
- Subcommands (`prog verb --option`) aren't described by the option struct;
  each program that wants them reads the verb itself. Worth a form for them?
  *2026-12-21:* a form for them: each verb is a container struct, in a nested
  struct named `verbs`, read as the outer one is, so verbs nest (`prog remote
  add`). Options before the verb are the outer struct's; `usage()` lists the
  verbs, and `prog VERB --help` the verb's options.
