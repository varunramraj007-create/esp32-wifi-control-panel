# Contributing

1. **Run the host tests first:** `make -C tests` (Ubuntu or WSL). They need no board.
2. **Keep hardware-free logic hardware-free.** Pure C (parsing, validation, maths)
   goes in `components/panel_core/`, with a test in `tests/`. Write the test first.
3. **Build without warnings:** `idf.py build` must not print any `warning:` lines.
   Check the rollback-demo build still works too (README, "What to flash").
4. **If you change a pin, a partition, a flash address or an API route, update
   `README.md`** (connections, flash map, API table) in the same pull request.
5. **Never trust input:** validate every form field and every value read back from NVS.
6. Commit messages: `feat: ...`, `fix: ...`, `docs: ...`, `test: ...`, `ci: ...`.
