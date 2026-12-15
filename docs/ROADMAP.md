# argument_parser: roadmap

## Where it is

Done and in wide use: almost every C++ program in `~/.local/src` reads its
command line with it, from [parse_gen](../../parse_gen/README.md) and
[cpp_fork](../../cpp_fork/README.md) to the desktop's
[wp_server](../../wp_server/README.md) and [wp_wm](../../wp_wm/README.md).
The rules are in the [specification](spec.md).

## Where it is going

Nothing planned beyond what its users ask for.

## Open questions

- Its reflection needs GCC 16's `-freflection`: keep it GCC-only until other
  compilers catch up?
- Subcommands (`prog verb --option`) aren't described by the option struct;
  each program that wants them reads the verb itself. Worth a form for them?
