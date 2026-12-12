# Coding rules

These rules apply to every component written for this project. They adapt
G. J. Holzmann's "The Power of Ten: Rules for Developing Safety-Critical
Code" to Genode's C++ dialect. They do not apply to third-party code such as
ported drivers or lwIP, which is contained by isolation instead.

| Rule | Requirement | Enforcement |
| --- | --- | --- |
| 1 | Simple control flow. No `goto`, no `setjmp`/`longjmp`, no recursion | clang-tidy (`cppcoreguidelines-avoid-goto`, `cert-err52-cpp`, `misc-no-recursion`) |
| 2 | Every loop has a fixed upper bound that is visible in the code. The framework's entrypoint event loop is the one exception | Review |
| 3 | No dynamic memory allocation after a component's construction. Accepted deviation: a server allocates session objects from quota donated by the client that opens the session | Rule check in `make lint`, clang-tidy `cppcoreguidelines-no-malloc`, review |
| 4 | No function longer than 60 lines. Cyclomatic complexity at most 10 | Lizard in `make lint`, CI |
| 5 | Checks are side-effect free and return an error value on failure. A component never aborts silently | Rule check in `make lint`, review |
| 6 | Declare data at the smallest possible scope | Compiler warnings, review |
| 7 | Check every return value. Validate every value that arrives over a session interface before using it | `-Werror`, review |
| 8 | Preprocessor limited to include guards and includes. No conditional compilation in own code | Preprocessor check in `make lint` |
| 9 | References over raw pointers. No pointer arithmetic, no function pointers. Virtual functions only where a Genode interface requires them | clang-tidy `cppcoreguidelines-pro-bounds-pointer-arithmetic`, rule check in `make lint`, review |
| 10 | Compile with all warnings as errors. Run the static analyser on every change and keep it at zero findings | Build, `make analyze`, `make tidy`, CI |

Error handling follows Genode's exception-free style (Genode Foundations
26.05, section 7.2): fallible operations return a value that the caller must
inspect.

Rule 3 does not bind third-party libraries. A component that links OpenSSL
or lwIP inherits their dynamic allocation, which is bounded only by the
component's RAM quota. Own code in such a component still follows rule 3:
the log forwarder keeps its records in a fixed-size ring and its frame in a
fixed buffer.

Logic that needs neither Genode nor libc (parsers, formatters, buffers)
lives in headers under `repos/endpoint/include` without Genode includes, so
that `make test` can build and run it on the host with sanitisers.

Rule 10 has one accepted deviation: a component that includes libc headers
is compiled without `-Wconversion`, because the FreeBSD headers do not pass
it (limitations register, entry 13). Its `target.mk` states this.

Rule 9 has one accepted deviation: a component that uses a C library with
a callback interface fills that library's callback tables with its own
static functions, which are function pointers. This is limited to the
tables themselves; own interfaces stay free of function pointers. The SSH
login test server does this for libssh ([libssh port](libssh-port.md)).

Every source file starts with an SPDX licence identifier. A patch to a
ported library carries that library's licence instead.
