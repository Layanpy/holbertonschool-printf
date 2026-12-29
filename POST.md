# AI as a Code Reviewer: What It Caught (and Missed) in Our printf's va_list Handling

## Introduction

I gave an AI tool our team's full `_printf` codebase and asked it to act as a code reviewer, not as an author. This post covers what it got right, what it missed, and what that says about trusting AI with low-level C.

`_printf` is a Holberton School project: rebuild the C standard library's `printf` using only `write`, `malloc`, `free` and the `<stdarg.h>` macros. Our version supports `%c`, `%s`, `%d`, `%i` and `%%`, across four source files:

- `_printf.c`: `_printf` walks the format string, and `handle_spec` dispatches each specifier.
- `print_functions.c`: `print_char`, `print_string`, `print_int`, plus a recursive `print_number`.
- `_putchar.c`: the only place output happens, one `write(1, &c, 1)` per character.
- `main.h`: prototypes and includes.

It compiles cleanly with `gcc -Wall -Werror -Wextra -pedantic -std=gnu89`. All the test results in this post come from `tests/edge_cases.c` in the repository.

**Scope:** I reviewed the whole codebase, but went deep on one area: how variadic arguments (`va_list`) are handled.

### How the program flows

```
_printf(format, ...)
  ├─ normal character → _putchar → write
  └─ '%' → handle_spec(next char, args)
             ├─ 'c'      → print_char(args)   → va_arg(args, int)
             ├─ 's'      → print_string(args) → va_arg(args, char *)
             ├─ 'd', 'i' → print_int(args)    → va_arg(args, int) → print_number
             ├─ '%'      → _putchar('%')        (no argument used)
             └─ other    → prints '%' + char    (no argument used)
```

### The dispatcher: an if chain, not function pointers

`handle_spec` is the dispatcher. It receives the character after `%` and the `va_list`, and returns how many characters it printed. It uses a chain of `if` statements. Each branch calls a printer with the same signature, `int f(va_list args)`.

Many `printf` implementations use a table of function pointers instead: an array of `{ char spec; int (*f)(va_list); }` entries. The dispatcher loops over the array, compares `spec` with the current character, and calls `f(args)` on a match. Adding a specifier then means adding one row to the table instead of one more `if`.

We kept the `if` chain because there are only four printers, and the chain is easier to read and debug at that size. Because all printers already share the same signature, moving to a function-pointer table would not need any change to the printers themselves.

## Team Collaboration

My teammate Haneen ([Haneen727](https://github.com/Haneen727)) and I built `_printf` together.

- **Pair programming:** we wrote the code together on one machine. That is why every commit with content is under my account: `main.h`, `_putchar.c`, `print_functions.c` and `_printf.c` were all committed on 5 Dec 2026.
- **My part at the keyboard:** I typed and committed the code, including the main loop in `_printf`, the `handle_spec` dispatcher, and the three printers.
- **Haneen's part:** she reviewed the code and checked it against the Betty style during our sessions. Her five "Update" commits on 9 Dec 2026 do not change any content.
- **Coordination for this review:** we split the focus areas so they would not overlap. I took **Variadic Argument Handling** and Haneen took **Error Handling & Edge Cases**. Where my analysis touches edge cases (the glibc comparison below), it is only to test the AI's claims, not to analyze error handling in depth.

## Focus Area: Variadic Argument Handling (`va_list`)

I chose variadic argument handling: how the code uses `va_start`, `va_arg`, `va_end` (and `va_copy`), and how argument lifetime and ordering are managed.

Why it matters in a `printf` implementation:

- `printf` is the textbook variadic function. Each conversion specifier (`%c`, `%s`, `%d`, `%i`) consumes exactly one argument, in order, from the `va_list`. `%%` and unknown specifiers consume none. If the cursor gets out of sync, the output is silently wrong.
- Variadic code has no type safety. The compiler cannot check that `%d` really receives an `int`, so correctness depends entirely on discipline.
- The C standard has precise, easy-to-miss rules about passing a `va_list` to another function. Code can break those rules and still work on one platform, which makes this a good test of whether an AI reviewer looks past "it compiles and runs".

## AI Prompt

I pasted all five files (`main.h`, `_printf.c`, `print_functions.c`, `_putchar.c`, `README.md`) below this exact prompt:

```
You are a senior C code reviewer. Below is the complete source of a custom _printf implementation written for a school project. The project rules allow only write, malloc, free and the va_* macros from <stdarg.h>, and the code must follow the Betty style (gnu89).

Review the code. Do NOT rewrite it, do NOT optimize it, and do NOT give fixed versions of any function. Only identify and explain issues.

Give feedback on:
1. Code structure and readability
2. Logical correctness
3. Memory safety and low-level concerns
4. Edge cases and undefined behavior
5. Efficiency and architectural decisions

Pay particular attention to variadic argument handling: va_start, va_arg, va_end, va_copy, and how the va_list is passed between functions. For each issue, cite the file and function, explain why it is a problem, and say how confident you are.
```

## Summary of AI Feedback

The AI found no memory-safety bugs. Its most serious finding was that the `va_list` is passed between functions in a way the C standard does not guarantee.

- **Structure and readability:** small, well-documented functions with a clear call path. It suggested replacing the `if` chain in `handle_spec` with a lookup table of function pointers, and expanding the README.
- **Logical correctness:** it said `INT_MIN` is handled correctly, `NULL` strings print `(null)`, and unknown specifiers and a trailing `%` behave the way standard `printf` does.
- **Memory safety:** there is no dynamic allocation, so no leaks are possible. But return values from `_putchar` / `write` are ignored in `print_string` and `print_number`, so a write failure gives a wrong character count.
- **Variadic handling (high confidence):** `va_list` is passed by value to `handle_spec` and then to `print_char` / `print_string` / `print_int`, which call `va_arg`. Under C11 §7.16p3 the caller's `va_list` is then indeterminate, yet `_printf` keeps using it. It works on x86-64 because there `va_list` is an array type. It also confirmed that `va_start` and `va_end` are paired on every return path, and that `va_arg(args, int)` is right for `%c`.
- **Efficiency:** one `write` system call per character is costly, and a local output buffer would cut that down. The recursion in `print_number` is at most 10 levels deep, which is fine.

## Critical Evaluation

The AI's `va_list` finding was correct and the most valuable thing in the review. But two of its "this matches standard printf" claims were wrong when I tested them.

### Classifying the feedback

| AI claim | My verdict | Why |
| --- | --- | --- |
| `va_list` passed by value, then reused after `va_arg` in a callee | Correct and useful | Matches C11 §7.16p3, details below |
| Ignored `_putchar` / `write` return values | Correct and useful | A failed write adds -1 to `count`, and `print_string` counts characters it never wrote |
| `INT_MIN`, `NULL` string, `va_arg(args, int)` for `%c` | Correct | Confirmed by the tests below; `char` promotes to `int` through `...` |
| One `write` per character is slow | Correct but generic | True, but it ignored the trade-off: a buffer adds flushing and error-path code to a 57-line file |
| Use a function-pointer table in `handle_spec` | Superficial | With 4 printers, an `if` chain is just as readable (see the dispatcher section above) |
| Expand the README | Superficial | Fair, but it says nothing about the code |
| Unknown specifier and trailing `%` behave like real `printf` | Incorrect / misleading | Tested against glibc, see below |

### Deep dive: the `va_list` hand-off

The chain is `_printf` → `handle_spec(format[i], args)` → `print_int(args)` → `va_arg(args, int)`. Each call passes `args` by value.

C11 §7.16p3 says that when a function calls `va_arg` on a `va_list` it received, the caller's copy becomes indeterminate. After that, the caller may only pass it to `va_end`.

The rule is broken in exactly one place: `_printf`. Its loop hands the same `args` to `handle_spec` again for every following specifier, after a callee has already run `va_arg` on it.

`handle_spec` does not break the rule. It also passes its copy to a callee that runs `va_arg`, but it returns right after that call and never touches `args` again, which the standard allows.

Why it still works for us: on x86-64 Linux (System V ABI), `va_list` is an array of one struct. I checked: `sizeof(va_list)` is 24 and `a[0]` is valid. An array argument decays to a pointer, so every callee advances the same cursor that `_printf` holds. That is why the test case `_printf("%d %d", 1, 2)` prints `1 2`.

On an ABI where `va_list` is a plain pointer or a struct copied by value (for example 32-bit x86, where it is a `char *`), each callee would advance only its own copy. `_printf`'s cursor would never move, and `_printf("%d %d", 1, 2)` would print `1 1`. The standard-conforming design is to pass a pointer to the `va_list` (`va_list *`) down the chain.

What the AI left out: it called this a portability issue, but did not show the concrete failure (`1 1`). It also did not say that our tests can never catch this, because they all run on the one platform where it works.

**Uncertainty:** I could not run a 32-bit build (the 32-bit libraries are not installed on my machine). So the `1 1` output is based on the standard and the ABI, not something I observed.

### Where I disagree with the AI

The AI said our edge-case behavior matches the real `printf`. To check, I wrote `tests/edge_cases.c`. It runs each case through `_printf`, or through glibc `printf` when compiled with `-DUSE_GLIBC`, and prints the output between `[ ]` followed by the return value.

```c
#define RUN(label, call) do { \
	int r; \
	fprintf(stderr, "%-22s [", label); \
	r = call; \
	fflush(stdout); \
	fprintf(stderr, "] ret=%d\n", r); \
} while (0)

RUN("trailing %", P("abc%"));
RUN("unknown %q", P("%q|"));
RUN("unknown %y", P("%y|"));
```

Captured output (Ubuntu 24.04, x86-64, GCC 13.3, glibc 2.39):

```
--- ours (_printf)
two ints               [1 2] ret=3
INT_MIN                [-2147483648] ret=11
NULL string            [(null)] ret=6
percent                [100%] ret=4
trailing %             [abc] ret=-1
unknown %q             [%q|] ret=3
unknown %y             [%y|] ret=3
--- glibc (printf)
two ints               [1 2] ret=3
INT_MIN                [-2147483648] ret=11
NULL string            [(null)] ret=6
percent                [100%] ret=4
trailing %             [] ret=-1
unknown %q             [%|] ret=2
unknown %y             [%y|] ret=3
```

Two cases contradict the AI:

- **Trailing `%` (`"abc%"`):** glibc prints nothing (`[]`) and returns -1. Ours prints `abc` and then returns -1. Both report the error, but ours has already produced output.
- **`"%q|"`:** glibc treats `q` as a length modifier (an old alias for `ll`), not as an unknown specifier, so it prints `%|` and returns 2. Ours prints `%q|` and returns 3.

The `%y` case shows that for a truly unknown specifier, both behave the same. The AI generalized from cases like that one to all of them, for behavior the C standard leaves undefined.

This is the most useful lesson of the exercise. The AI stated these claims confidently, and they were wrong in detail. Only running the code exposed that.

## Reflection on AI as a Reviewer

The AI was a strong second reader for rules that are written down, and a weak one for behavior that has to be observed.

**Strengths**

- It knew the C standard's `va_list` rule and cited it, which I would likely have missed. The code works, compiles without warnings, and passes every test I wrote.
- It covered the whole codebase in seconds and caught small issues like ignored return values that are easy to skip in a manual read.
- When asked to rate its confidence, it did, which made it easier to decide what to verify first.

**Limitations**

- It cannot run the code, so claims about runtime behavior ("this matches printf") were assumptions dressed as facts.
- It filled the review with generic advice (lookup tables, buffering, README) that sounds senior but changes little for a project this size.
- It stated a portability problem without showing the concrete failure (`1 1`), which is what makes the problem convincing.

**Risks in low-level C**

- Undefined behavior often works on the reviewer's assumed platform. An AI that reasons "this works" can reinforce exactly the bugs that only show up on other compilers or architectures.
- Confident, fluent wording makes wrong claims hard to spot. Without the test harness, I would have accepted the glibc comparison.
- A reviewer that does not rewrite code is safer, but its findings still need a human to reproduce them before they count.

## Conclusion

AI should be trusted as a reviewer of systems code only for what a human then verifies.

I would use it again as a first pass: it is fast, it knows the standard better than I do in places, and it found a real `va_list` problem that tests would never catch on my machine. I would not trust it for claims about runtime behavior, platform details or "what real printf does". Two of those claims were wrong in this review.

My rule from now on: every AI finding about C is a hypothesis until I can point to the line in the standard or reproduce it with a test.
