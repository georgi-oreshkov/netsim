# netsim

Qt + SQLite network topology editor and simulator: course project for *Програмни езици* (тема 57).

- `docs/user-guide.md`: how to use the app, simulation rules, demo script
- `docs/uml/`: full UML class diagram
- Design notes (requirement → file map, DB schema, defence notes) are in the Obsidian vault:
  `home/uni/PE course project/PE course project - index.md`.

```sh
cmake -S . -B build -G Ninja
cmake --build build
./build/src/netsim
ctest --test-dir build --output-on-failure
```

`./run.sh` does a fresh build (deletes `build/`) and starts the app; `./run.sh Release` for a Release build.
