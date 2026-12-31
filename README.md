<p align="center">
  <img src="https://static.wikia.nocookie.net/crashban/images/0/09/Warped_logo.png" width="360" alt="Crash Bandicoot: Warped">
</p>

<h1 align="center">Crash Bandicoot: Warped Decompilation</h1>

<p align="center">
  Readable C that compiles to the exact bytes of the PlayStation game
</p>

<p align="center">
  <a href="#building">Building</a> ·
  <a href="#documentation">Documentation</a> ·
  <a href="CONTRIBUTING.md">Contributing</a> ·
  <a href="https://discord.gg/kmCPpW4KvJ">Discord</a>
</p>

<p align="center">
  <a href="https://github.com/denzi-gh/crash-warped-decomp/actions/workflows/check.yml"><img src="https://img.shields.io/github/actions/workflow/status/denzi-gh/crash-warped-decomp/check.yml?branch=main&style=flat-square&label=check" alt="check"></a>
  <img src="https://img.shields.io/badge/target-SCUS--94244-0084ff?style=flat-square" alt="target SCUS-94244">
  <a href="https://discord.gg/kmCPpW4KvJ"><img src="https://img.shields.io/badge/discord-join-5865F2?style=flat-square&logo=discord&logoColor=white" alt="discord"></a>
</p>

---

<p align="center">
  <img src="https://github.com/denzi-gh/crash-warped-decomp/raw/progress/progress.svg" alt="Progress of main">
</p>

A function only counts as matching if its bytes are identical and its C passed the [search for tricks](docs/source.md).

## Target

US release, SCUS-94244. The repository contains no game data: you need your own copy of the game.

| File | Size (bytes) | SHA-1 |
| --- | ---: | --- |
| `SCUS_942.44` | 333,824 | `ffa9252384eb16ce5ae14061bb87c86701ab4893` |
| `S0/WARPSCUS.BIN` | 14,336 | `9b1e33ea420eeb1ecef29ceb01502fb17cb34708` |

## Building

Needs Python 3.11+, Docker and your disc image.

```sh
python tools/setup.py "path/to/Crash Bandicoot - Warped (USA).cue"
python tools/container.py python configure.py
python tools/container.py ninja
```

`setup.py` downloads the original compiler and takes the two files from your disc. `ninja` rebuilds both and stops if a
single byte differs.

## Documentation

- **Game:** [Objects](docs/objects.md) · [Object programs](docs/programs.md) · [Events](docs/events.md) ·
  [Camera](docs/camera.md) · [Collisions](docs/collisions.md) · [Drawing](docs/drawing.md) ·
  [Sound](docs/sound.md) · [Level pages](docs/pages.md) · [Memory card and videos](docs/memory_card.md)
- **Original build:** [Compiler](docs/compiler.md) · [Files](docs/files.md) · [Assembly](docs/assembly.md) ·
  [Sony's libraries](docs/libraries.md)
- **Tools:** [Comparing](docs/comparison.md) · [Checking the C code](docs/source.md)

## Contributing

Pull requests are welcome, also for functions that do not match yet. Start with [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

- [splat](https://github.com/ethteck/splat), [objdiff](https://github.com/encounter/objdiff) and
  [wibo](https://github.com/decompals/wibo)
- [c1](https://github.com/wurlyfox/c1), the decompilation of the first game, for facts and names
- [psx_psyq_signatures](https://github.com/lab313ru/psx_psyq_signatures) for the names of Sony's functions

---

<p align="center">
  <sub>A fan project for preservation, not affiliated with or endorsed by Activision, Naughty Dog or Sony.</sub>
</p>
