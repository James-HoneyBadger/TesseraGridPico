# TesseraGrid Pico

*Honey Badger Universe LLC*

A planned native cellular automata application for PicoCalc running Pico/OS,
inspired by [Tessera Grid](https://github.com/James-HoneyBadger/TesseraGrid).

**Status: planning and engineering setup. No working firmware or hardware
qualification is claimed.**

The first independently maintained Honey Badger application project targeting
Pico/OS. Targets: Raspberry Pi Pico (RP2040), Pico 2 (RP2350),
and Pico 2 W (RP2350). Bounded memory, offline operation and responsive
controls are design requirements. Wi-Fi is not required.

## Development

Fedora 44 ARM64 is the current development host (Slackware AMD64 remains an alternate host). Start with the
[implementation kickoff](docs/ai-prompts/00-KICKOFF.md) and
[phased prompts](docs/ai-prompts/README.md). See [progress](PROGRESS.md).
A separately installable MAPP is preferred if the SDK permits it; the
integration decision is still open.

## Related projects

- [Pico/OS](https://github.com/James-HoneyBadger/PicoOS)
- [Tessera Grid](https://github.com/James-HoneyBadger/TesseraGrid)
- [Honey Badger Universe LLC](https://github.com/James-HoneyBadger)

## License and standards

New first-party work is GPL-3.0-only; preserve applicable third-party
licenses and MIT attribution for reused desktop Tessera Grid code.
See [LICENSE](LICENSE), [HBSS](HBSS.md) and [community conduct](CODE_OF_CONDUCT.md).
