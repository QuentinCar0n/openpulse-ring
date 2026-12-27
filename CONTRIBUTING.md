# Contributing

Bench reports, bug reports, questions and pull requests are welcome.

## Before a pull request

1. `cd firmware && make test mutate demo`
2. `cd tools && python3 -m unittest discover -s tests`
3. New behaviour comes with a test that fails without it. New checks in the C code also get a line in `tests/mutate.py`.
4. For register work, name the datasheet, revision and page.
5. A change to the recording format changes C writer, Python reader and `docs/record-format.md` together. Old recordings must stay readable.
6. A change to `ringcalc` or to the plans in `duty.c` changes the tables in `docs/battery.md`. A test compares them.

## Style

- C11, four spaces, no allocation and no operating system calls in `src/`.
- Python: standard library only.
- Comments explain why. Plain words, short sentences.
- Say what was measured, what was calculated, what was simulated and what is a guess.

## Your rights, and those of others

Only submit work that is yours to give, or whose licence allows it, and name the source. By submitting, you license it under Apache 2.0.

- No code under the GPL or a similar licence, and nothing from a repository without a licence.
- No shapes, names, texts or drawings of commercial rings.
- No recordings of people, and no datasheets.
