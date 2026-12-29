# _printf

A custom implementation of the C standard library function `printf`, written for the Holberton School `printf` project.

`_printf` writes formatted output to standard output and returns the number of characters printed.

## Authors

- **Layan Ali** ([Layanpy](https://github.com/Layanpy))
- **Haneen** ([Haneen727](https://github.com/Haneen727))

## Requirements and constraints

- Ubuntu 20.04 LTS or later, compiled with `gcc`
- Compiled with the flags `-Wall -Werror -Wextra -pedantic -std=gnu89`
- Code follows the [Betty](https://github.com/holbertonschool/Betty) style
- Allowed functions and macros only: `write`, `malloc`, `free`, `va_start`, `va_end`, `va_copy`, `va_arg`
- No global variables, and no more than 5 functions per file
- All prototypes are in `main.h`, which has an include guard

## Compilation

```sh
gcc -Wall -Werror -Wextra -pedantic -std=gnu89 *.c -o printf
```

The repository has no `main` function. Add your own test file, or use the one in `tests/` (see [Testing](#testing)).

## Usage

```c
#include "main.h"

int main(void)
{
	int len;

	len = _printf("Hello, %s! You are %d years old.\n", "Layan", 20);
	_printf("That line had %i characters%c\n", len, '.');
	_printf("Progress: 100%%\n");
	return (0);
}
```

Output:

```
Hello, Layan! You are 20 years old.
That line had 36 characters.
Progress: 100%
```

## Supported conversion specifiers

| Specifier | Argument type | Output |
| --- | --- | --- |
| `%c` | `int` (promoted from `char`) | a single character |
| `%s` | `char *` | a string; `(null)` if the pointer is `NULL` |
| `%d` | `int` | a signed decimal integer |
| `%i` | `int` | a signed decimal integer (same as `%d`) |
| `%%` | none | a literal `%` |

Flags, field width, precision and length modifiers are not supported.

## Return value

- The number of characters printed (not counting the terminating null byte).
- `-1` if `format` is `NULL`.
- `-1` if `format` ends with a single `%`. Characters before it have already been printed.

## Behavior notes

- **Unknown specifiers** (for example `%y`) are printed as-is: `%` followed by the character, counted as 2 characters. No argument is consumed.
- **`INT_MIN`:** `print_int` converts a negative value to `unsigned int` before negating it (`-(unsigned int)n`). Negating `INT_MIN` as a signed `int` would overflow, which is undefined behavior. Negating it as `unsigned int` is well defined and gives `2147483648`.
- **Output:** every character goes through `_putchar`, which calls `write(1, &c, 1)`. There is no output buffer.

## How it works

```
_printf(format, ...)
  └─ walks format one character at a time
       ├─ normal character → _putchar
       └─ '%' → handle_spec(next char, args)
                 ├─ 'c'       → print_char(args)
                 ├─ 's'       → print_string(args)
                 ├─ 'd', 'i'  → print_int(args) → print_number (recursive)
                 ├─ '%'       → _putchar('%')
                 └─ other     → prints '%' and the character
```

`handle_spec` is the dispatcher. It uses an `if` chain, not a table of function pointers.

## File structure

| File | Contents |
| --- | --- |
| `main.h` | Include guard, `<stdarg.h>` / `<stddef.h>` includes, all prototypes |
| `_printf.c` | `_printf` (main loop) and `handle_spec` (dispatcher) |
| `print_functions.c` | `print_char`, `print_string`, `print_int`, `print_number` |
| `_putchar.c` | `_putchar`, the only function that calls `write` |
| `tests/edge_cases.c` | Edge-case tests that compare `_printf` with glibc `printf` |
| `POST.md` | Technical blog post: AI-assisted review of this codebase |

## Testing

`tests/edge_cases.c` runs each case through `_printf`, or through glibc `printf` when built with `-DUSE_GLIBC`. It prints the output between `[ ]` and the return value, so the two builds can be compared line by line.

```sh
cd tests
gcc -Wall -Werror -Wextra -pedantic -std=gnu89 -Wno-format \
    ../_printf.c ../_putchar.c ../print_functions.c edge_cases.c -o ours
gcc -Wall -Werror -Wextra -pedantic -std=gnu89 -Wno-format -DUSE_GLIBC \
    ../_printf.c ../_putchar.c ../print_functions.c edge_cases.c -o glibc
./ours 2>&1
./glibc 2>&1
```

`-Wno-format` is needed because some cases (`%q`, `%y`, a trailing `%`) are invalid on purpose.

Results on Ubuntu 24.04, x86-64, GCC 13.3, glibc 2.39:

| Case | `_printf` output | `_printf` returns | glibc output | glibc returns |
| --- | --- | --- | --- | --- |
| `"%d %d", 1, 2` | `1 2` | 3 | `1 2` | 3 |
| `"%d", INT_MIN` | `-2147483648` | 11 | `-2147483648` | 11 |
| `"%s", NULL` | `(null)` | 6 | `(null)` | 6 |
| `"100%%"` | `100%` | 4 | `100%` | 4 |
| `"abc%"` | `abc` | -1 | *(nothing)* | -1 |
| `"%q\|"` | `%q\|` | 3 | `%\|` | 2 |
| `"%y\|"` | `%y\|` | 3 | `%y\|` | 3 |

The last three rows are cases the C standard leaves undefined, so differences there are expected.

## Known limitations

- The `va_list` is passed by value to `handle_spec` and the `print_*` functions. This works on x86-64 Linux but is not guaranteed by the C standard (C11 §7.16p3). See `POST.md` for details.
- Return values of `_putchar` are not checked in `print_string` and `print_number`, so a failed `write` can make the returned count wrong.
- One `write` system call per character.
