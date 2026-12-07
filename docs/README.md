# netsim docs

| File | What |
|---|---|
| [user-guide.md](user-guide.md) | Build, use the app, simulation rules, save/open, and a 5-minute demo script for the defence |
| [uml/class-diagram.mmd](uml/class-diagram.mmd) | Full UML class diagram (Mermaid source, matches the headers as of 2026-11-26) |
| `uml/class-diagram.svg` / `.png` | Rendered diagram (see below) |

Design rationale, the requirement → file map, the DB schema and the defence notes are in the Obsidian vault:
`home/uni/PE course project/PE course project - index.md`.

## Rendering the UML

Paste `uml/class-diagram.mmd` into <https://mermaid.live> and export SVG/PNG, or with mermaid-cli:

```sh
cd docs/uml
npx -y @mermaid-js/mermaid-cli -i class-diagram.mmd -o class-diagram.svg -b white
npx -y @mermaid-js/mermaid-cli -i class-diagram.mmd -o class-diagram.png -b white --size 8000
```

The SVG's labels are HTML (`<foreignObject>`): fine in a browser, blank in Inkscape, LibreOffice
and most image viewers. Use the PNG for printing or a PDF. `--size 8000` matters (mermaid-cli 12; older versions call it `-w`): the diagram is about
5800×7000 px, and without it you get an unreadable ~1600 px image.
Don't set `htmlLabels: false`: Mermaid then strips the spaces from member lines (`-intid_`).

Notation: `+` public, `-` private, `#` protected, `*` pure virtual, `$` static / free function.
Arrows: `<|--` inheritance, `<|..` implements interface, `*--` owns (composition),
`-->` holds a reference, `..>` uses / depends on.
