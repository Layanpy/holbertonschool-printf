AI as a Code Reviewer: What It Caught (and Missed) in My printf’s va_list Handling
Introduction
I gave an AI tool our team’s full _printf codebase and asked it to act as a code reviewer, not as an author. This post is about what it got right, what it missed, and what that says about trusting AI with low-level C.
_printf is a Holberton School project: rebuild the C standard library’s printf using only write, malloc, free and the <stdarg.h> macros. Our version (built with a teammate) supports %c, %s, %d, %i and %%, across five files:
• _printf.c: walks the format string and sends each specifier to a dispatcher, handle_spec.
• print_functions.c: print_char, print_string, print_int, plus a recursive print_number.
• _putchar.c: the only place output happens, one write(1, &c, 1) per character.
• main.h: prototypes and includes.
The call path is _printf → handle_spec → print_* → _putchar → write. It compiles cleanly with gcc -Wall -Werror -Wextra -pedantic -std=gnu89 and passes my manual tests on Linux x86-64.
Scope: I reviewed the whole codebase, but went deep on one area: how variadic arguments (va_list) are handled.
Focus Area: Variadic Argument Handling (va_list)
I chose variadic argument handling: how the code uses va_start, va_arg, va_end (and va_copy), and how argument lifetime and ordering are managed.
Why it matters in a printf implementation:
• printf is the textbook variadic function. Every specifier consumes exactly one argument, in order, from a va_list. If that cursor gets out of sync, the output is silently wrong.
• Variadic code has no type safety. The compiler cannot check that %d really receives an int, so correctness depends entirely on discipline.
• The C standard has precise, easy-to-miss rules about passing a va_list to another function. Code can break those rules and still work on one platform, which makes this a good test of whether an AI reviewer looks past “it compiles and runs”.
My teammate took a different focus area, so our two analyses do not overlap.
AI Prompt
I pasted all five files (main.h, _printf.c, print_functions.c, _putchar.c, README.md) below this exact prompt:
You are a senior C code reviewer. Below is the complete source of a custom _printf implementation written for a school project. The project rules allow only write, malloc, free and the va_* macros from <stdarg.h>, and the code must follow the Betty style (gnu89).

Review the code. Do NOT rewrite it, do NOT optimize it, and do NOT give fixed versions of any function. Only identify and explain issues.

Give feedback on:
1. Code structure and readability
2. Logical correctness
3. Memory safety and low-level concerns
4. Edge cases and undefined behavior
5. Efficiency and architectural decisions

Pay particular attention to variadic argument handling: va_start, va_arg, va_end, va_copy, and how the va_list is passed between functions. For each issue, cite the file and function, explain why it is a problem, and say how confident you are.
Summary of AI Feedback
The AI found no memory-safety bugs. Its most serious finding was that the va_list is passed between functions in a way the C standard does not guarantee. In short:
• Structure and readability: small, well-documented functions with a clear call path. It suggested replacing the if chain in handle_spec with a lookup table of function pointers, and expanding the README.
• Logical correctness: it said INT_MIN is handled correctly, NULL strings print (null), and that unknown specifiers and a trailing % behave the way standard printf does.
• Memory safety: there is no dynamic allocation, so no leaks are possible. But return values from _putchar / write are ignored in print_string and print_number, so a write failure gives a wrong character count.
• Variadic handling (high confidence): va_list is passed by value to handle_spec and then to print_char / print_string / print_int, which call va_arg. Under C11 §7.16p3 the caller’s va_list is then indeterminate, yet _printf keeps using it. It works on x86-64 because there va_list is an array type. It also confirmed that va_start and va_end are paired on every return path, and that va_arg(args, int) is right for %c.
• Efficiency: one write system call per character is costly, and a local output buffer would cut that down. The recursion in print_number is at most 10 levels deep, which is fine.
Critical Evaluation
The AI’s va_list finding was correct and the most valuable thing in the review. But two of its “this matches standard printf” claims were wrong when I actually tested them.
Classifying the feedback
AI claim	My verdict	Why
va_list passed by value, then reused after va_arg in a callee	Correct and useful	Matches C11 §7.16p3, details below
Ignored _putchar / write return values	Correct and useful	A failed write adds -1 to count, and print_string counts characters it never wrote
INT_MIN, NULL string, va_arg(args, int) for %c	Correct	I tested INT_MIN and NULL myself, and char promotes to int through ...
One write per character is slow	Correct but generic	True, but it ignored the trade-off: a buffer adds flushing and error-path code to a 57-line project
Use a function-pointer table in handle_spec	Superficial	With 4 specifiers, an if chain is just as readable; it only pays off with more specifiers
Expand the README	Superficial	Fair, but it says nothing about the code
Unknown specifier and trailing % behave like real printf	Incorrect / misleading	Tested against glibc, see below
Deep dive: the va_list hand-off
The chain is _printf → handle_spec(format[i], args) → print_int(args) → va_arg(args, int). Each call passes args by value. The C standard says that when a function calls va_arg on a va_list it received, the caller’s copy becomes indeterminate. The caller may only pass it to va_end after that. _printf does the opposite: it loops and hands the same args to the next specifier.
Why it still works for us: on x86-64 Linux (System V ABI), va_list is an array of one struct. I checked: sizeof(va_list) is 24 and a[0] is valid. An array argument decays to a pointer, so every callee advances the same cursor that _printf holds.
On an ABI where va_list is a plain pointer or a struct copied by value (for example 32-bit x86, where it is a char *), each callee would advance only its own copy. Then _printf("%d %d", 1, 2) would print 1 1. The standard-conforming design is to pass a pointer to the va_list (va_list *) down the chain.
Where the AI was incomplete: it called this a “portability issue”, but did not point out that the bug happens on two levels (_printf → handle_spec and handle_spec → print_*). It also did not say that our tests can never catch this, because they all run on the one platform where it works.
Uncertainty: I could not run a 32-bit build (the 32-bit libraries are not installed on my machine). So the 1 1 output is based on the standard and the ABI, not something I observed.
Where I disagree with the AI
The AI said our edge-case behavior matches the real printf. I compiled the same inputs against glibc:
• "abc%" (trailing %): glibc prints nothing and returns -1. Ours prints abc and then returns -1. Both return the error, but ours has already produced output.
• "%q|": glibc treats q as a length modifier (an old alias for ll), not as an unknown specifier, so it prints %|. Ours prints %q|. The AI assumed one “standard” behavior for something the C standard leaves undefined.
This is the most useful lesson of the exercise. The AI stated these claims confidently, and they were wrong in detail. Only running the code exposed that.
Reflection on AI as a Reviewer
The AI was a strong second reader for rules that are written down, and a weak one for behavior that has to be observed.
Strengths
• It knew the C standard’s va_list rule and cited it, which I would likely have missed. The code works, compiles without warnings, and passes every test I wrote.
• It covered the whole codebase in seconds and caught small issues like ignored return values that are easy to skip in a manual read.
• When asked to rate its confidence, it did, which made it easier to decide what to verify first.
Limitations
• It cannot run the code, so claims about runtime behavior (“this matches printf”) were assumptions dressed as facts.
• It filled the review with generic advice (lookup tables, buffering, README) that sounds senior but changes little for a project this size.
• It stated a portability problem without showing the concrete failure (1 1), which is what makes the problem convincing.
Risks in low-level C
• Undefined behavior often works on the reviewer’s assumed platform. An AI that reasons “this works” can reinforce exactly the bugs that only show up on other compilers or architectures.
• Confident, fluent wording makes wrong claims hard to spot. Without testing, I would have accepted the glibc comparison.
• A reviewer that does not rewrite code is safer, but its findings still need a human to reproduce them before they count.
Conclusion
AI should be trusted as a reviewer of systems code only for what a human then verifies.
I would use it again as a first pass: it is fast, it knows the standard better than I do in places, and it found a real va_list bug that tests would never catch on my machine. I would not trust it for claims about runtime behavior, platform details or “what real printf does”. Two of those claims were wrong in this review.
My rule from now on: every AI finding about C is a hypothesis until I can point to the line in the standard or reproduce it with a test.
#C #SystemsProgramming #CodeReview #AI #HolbertonSchool
