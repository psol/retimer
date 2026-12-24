# Retimer

A kitchen timer that counts down the total cooking time and, above all, reminds
you at regular intervals to act on the food: toss the grilled vegetables, baste
the roast, fold the bread dough.

Retimer is a physical device, with its own electronics and firmware. No app, no
phone.

## Version 2

When I grill vegetables, I need a regular reminder to check on the food. I used
to set my kitchen timer to 5 minutes and restart it every time it went off.
Except I often forgot to restart it. The first retimer was a quick prototype to
test a better workflow: a timer that re-triggers by itself.

The second generation is a more user friendly version based on an M5Stack CoreInk.

![Retimer version 2 on the M5Stack CoreInk, counting down in front of a pan](docs/img/retimer_3041.jpg)

The new retimer is designed from a written specification. Its goals:

- **Two timers**: a total timer, plus an optional reminder that repeats during
  the countdown, measured from the moment you acknowledge it.
- **No modes, no start button**: you set the time, and the countdown starts by
  itself in a few seconds. Turning the total back to zero stops it.
  Both timers can be adjusted while counting down.
- **Unobtrusive alerts**: a short beep sequence once, then a silent visual alert
  until you acknowledge it, so you can tell when you missed one. Likewise
  a chronometer automatically starts if you don't acknowledge the main alert.
- **Long battery life**: the microcontroller sleeps between events and is woken
  by a hardware timer or a user action. Plus, of course, an e-ink display.
- **Everything on the device**: no app, no connection.

The hardware is an
[M5Stack CoreInk](https://docs.m5stack.com/en/core/coreink) (ESP32, 1.54" e-ink
display, three-way wheel, buzzer) that was available at no cost. It started as
a tactical choice (I had one laying around) to find out whether e-ink was fast
enough for a kitchen timer.

With its built-in buzzer, battery, RTC, control wheel and small form factor, it proved
very effective, so the project stayed on it and adjusted to it.

The settings are grounded in real recipes. To choose how the wheel steps
through durations, and which round values it should jump to when held, we
analysed the cooking times of 1,757 recipes (1,520 French recipes from five
sites, 237 Yotam Ottolenghi recipes from the Guardian), separating timed
cooking from preparation and from "until golden" cues. Eight values (10, 5,
2, 15, 20, 1, 30 and 3 minutes) cover 76% of cooking times; above 5 minutes,
every time is a whole minute. The method, tools, data and summary (in
French) are in [docs/recherche/recettes/](docs/recherche/recettes/synthese.md).

Firmware: C11 on ESP-IDF. The timer logic is independent from the hardware and
is unit-tested on the development machine. The whole toolchain runs natively on
Apple Silicon Macs, without Rosetta.

Note however that it compiles to a first generation CoreInk. The newer model
have a different display controller so it would require small changes to the logic.

## Version 1 (2020): the PyBadge prototype

![The 2020 prototype, alarm going off](docs/img/retimer_1055.jpg)

It ran on an off-the-shelf [Adafruit PyBadge](https://www.adafruit.com/product/4200)
in CircuitPython 5.3, with:

- one repeating "retimer" and two one-shot timers, set with the d-pad;
- hands-free acknowledgement by covering the light sensor;
- NeoPixels and the speaker for alarms.

What it proved: a timer that keeps reminding you is genuinely useful in the
kitchen. What it also showed:

- no sleep mode, so the battery drains quickly;
- three fixed timers are less natural than one total timer plus one reminder;
- the light sensor is unreliable in a dim kitchen;
- the code is tied to CircuitPython 5.3: it still runs on the original board,
  but a new board with a current CircuitPython would need a port.

The prototype is archived under the [`v1.1` tag](https://github.com/psol/retimer/tree/v1.1)
(`git checkout v1.1`). It is no longer maintained.

Project documents (in French):

- [SPEC.md](SPEC.md): the functional requirements of the timer on the CoreInk (controls included), each with a stable identifier;
- [docs/EINK.md](docs/EINK.md): how the e-ink display behaves, including the screen state machine, with numbered `INK-xx` requirements;
- [docs/identifiants-retires.md](docs/identifiants-retires.md): retired requirement identifiers, never reused;
- [docs/coreink.md](docs/coreink.md): CoreInk hardware notes and design decisions (sleep, power-off, 24-hour refresh);
- [docs/verifications-carte.md](docs/verifications-carte.md): dated on-board checks and their results;
- [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md): testing, field trials and versioning method;
- [docs/PLAN.md](docs/PLAN.md): what remains to be done;
- [CLAUDE.md](CLAUDE.md): working rules, hardware choice and software architecture;
- [docs/comparaison-materiel.md](docs/comparaison-materiel.md): hardware comparison.
- [docs/recherche/recettes/synthese.md](docs/recherche/recettes/synthese.md): cooking times found in 1,757 recipes, used to choose the wheel steps and round values.

## Built with AI

Version 2 is developed with an AI coding assistant,
[Claude Code](https://claude.com/claude-code). This is a deliberate choice for a
one-person hobby project: the assistant drafts specifications, compares
hardware, writes code and tests, while the human decides, reviews and cooks.

The method is meant to keep the human in control:

- **Specification first.** Requirements are written and agreed in SPEC.md before
  any code. Each one has a stable identifier (`DEM-01`, `ACQ-04`…) quoted in
  commits, pull requests, tests and code comments, so every line can be traced
  back to a decision.
- **Written working rules.** CLAUDE.md tells the assistant how to work on this
  repository: what it may change, what it must ask about first.
- **Human review.** Every change goes through a pull request reviewed by the
  author before it reaches `master`.
- **Tests before trust.** The timer logic is covered by automated tests; the
  device itself is validated by a person using it in a real kitchen.

## Project layout

| Path | Content |
|---|---|
| `components/constants`, `adjust`, `kitchen_timer`, `controller`, `render`, `boot_cause` | Timer logic (the screen state machine), screen rendering and boot-cause decision. Plain C11, no hardware dependency, unit-tested on the development machine. |
| `components/input`, `eink_display`, `signals`, `power`, `program_store`, `rtc_alarm`, `refresh_log` | CoreInk drivers: buttons, e-ink display, buzzer, sleep and power-off, last program and 24-hour refresh log in flash, BM8563 clock alarm. Their logic (input events, partial or full refresh, alarm sequence, log) has no hardware dependency and is unit-tested on the host; the hardware part is in each `coreink/` folder or `*_nvs.c` file. |
| `main/` | Firmware entry point: wires the components together. |
| `test/host/` | Host unit tests (Unity, CMake), with reference screen images. |
| `test/board/diagnostic/` | On-board diagnostic app, one step per driver. |
| `test/board/discharge/` | Battery discharge app: drains the battery in a few hours and logs its voltage every minute, to calibrate the battery indicator thresholds. |
| `test/board/rtc_alarm/` | Trial app for the BM8563 clock alarm (wake-up from power-off), used to design the 24-hour full refresh. |
| `docs/` | Plan, hardware notes, on-board checklist, field-trial templates. |

## Building

The firmware uses [ESP-IDF v5.4.1](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/get-started/),
whose tools are published natively for Apple Silicon.

```
. ~/esp/esp-idf/export.sh
idf.py set-target esp32
idf.py -p /dev/cu.usbserial-XXXX build flash monitor
```

Check that the toolchain is native: `file $(which xtensa-esp32-elf-gcc)`
must say `arm64`.

## Running the tests

The timer logic is tested on the development machine, no board needed:

```
cmake -S test/host -B test/host/build
cmake --build test/host/build
ctest --test-dir test/host/build --output-on-failure
python3 tools/coverage.py
```

Each test is named after the requirement it checks (`test_ECH_05_…`).
`tools/coverage.py` lists the requirements of SPEC.md part 1 and of
docs/EINK.md that have no test. Screen tests compare the rendered images with `test/host/references/`;
`python3 tools/screens.py` turns them into the PNG files of `docs/ecrans/`.

GitHub Actions runs the host tests on macOS arm64 and builds the firmware on each pull request.

## License

See [LICENSE](LICENSE). The e-ink driver reuses the panel initialisation
sequence of M5GFX and LovyanGFX: see [LICENSES/](LICENSES/).
