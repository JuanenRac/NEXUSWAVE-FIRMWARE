# Changelog

## [Unreleased]

## [0.0.7] - Project information and test checks

- Project manifest: maturity `functional`, shown by the README files and the banner. Tried with automated tests and simulation, not on real hardware.
- Shared project tool: `ctest` runs with `--no-tests=error`, so a test build that registers no test fails instead of passing.
- The changelog is no longer merged with `merge=union`, which left entries repeated or in the wrong section.

## [0.0.6] - Node link state, roll back and serial readings

- Serial port of every node: `readings` shows what the web panel shows (the state of the network paths included), with its mark when it is simulated.
- Serial port of every node with a simulation: `sim` lists its modes and `sim <mode>` switches one on or off. A command of the node itself keeps priority.
- Serial port: `status` also gives the state of the link with the server, the times it was lost and the health messages of the node.
- Web panel: the status shows the link with the server (not set up, not connected or connected) and the times it was lost, in eight languages.
- Web panel: with one of the two update switches on, a button goes back to the previous image and restarts, after a confirmation (`POST /api/update/revert`). It is refused while the node says that a restart would cut something.
- A node with `update_github` on no longer takes again, by itself, a version that failed its self-test or that a person went back from (`rolled_back_before`). A person who asks for it still gets it.
- A look for a newer release that could not reach GitHub or whose download failed is tried again after 15 minutes, then twice as long each time, up to the usual period.
  The seven entries above are tried with tests on a PC only, not on a board; a node takes them once its copy of the base is brought up to date.
- Web panel of a node: names in eight languages for the readings, settings and simulations that the RDS node and the IP audio node add (next RDS groups, who changed the settings, network paths, clock drift and others, and the RDS inputs that showed their internal names), with the units ppm, µs and ms. Tried on a PC, not on a board.
- Common base: `audio_link_align` can be set on the web panel and over the serial port (empty leaves it as the image was built). A node takes it once its copy of the base and its audio settings are brought up to date.
- Web panel of a node: with `update_github` on, a button looks for a newer release on GitHub at once and says how it went (`POST` and `GET /api/update/github`), in eight languages. Host tests only.
- No update and no roll back starts while the node says that a restart would cut something.
- Web panel of a node: every password field has a button that shows what is typed and hides it again.

## [0.0.5] - Grouped node settings, own functions and reserve power timetable

- New settings `power_fallback` (`link`) and `power_fallback_delay_s` (300): when a node that controls a transmitter takes the server as gone.

- Web panel: a function that puts a warning on air is switched only after a confirmation, which the node asks for too. Texts for traffic messages and emergency warnings in eight languages.

- Web panel: the settings are grouped by area (node and network, panel and updates, audio on the network, transmitter power) with names in eight languages, and everything that is on or off is chosen from a list. Tried on a PC, not on a board.
- Web panel: a node can offer functions of its own that are switched or set there and used at once, only from a signed-in session.
- New settings for the power timetable of a node that controls a transmitter: `power_schedule` (off), `power_slots` and `power_utc_offset_min`.
- The stored settings may take up to 2048 bytes. An older image reads at most 1024.

## [0.0.4] - Secure web panel, broker link and package updates for the nodes

- Web panel: a node with a simulation offers it to the signed-in administrator, who switches it on and off there (`POST /api/sim`); off at every start, marked as simulated, and closed with `set panel_sim 0`. Eight languages. Tried on a PC, not on a board.
- New settings `power_control` (off) and `max_power_w` (0: none set) for a node that controls a transmitter. A node receives the settings of its start, and `transmitter.status` is now taken by the server.
- Web panel: the names of a list of programme service names are numbered, and the texts of a station are shown as sent.
- README (eight languages): the sections on what the repository does today and the number of automated tests are up to date.
- CI: a push starts the workflows only on `main`, so a pull request is no longer checked twice.
- Settings of network audio (multicast, redundancy, RTCP, PTP, link offset, announcements, jitter), each empty as delivered: they are on the serial port and in the web panel. Used by the nodes that receive audio.

- Web panel: a section with the readings of the node, refreshed every 3 seconds, with a clear warning when they are simulated, and a new look in white, silver and blue. Eight languages. Asking for the readings does not keep a session alive. Tried on a PC, not on a board.
- A node can now raise alarms over MQTT (`node.alarm.event`): sent when they change and again after each connection. `transmitter.status` is a new telemetry type of the nodes; the server does not take it yet.
- A node can publish its readings over MQTT, off by default (`mqtt readings <ms>` on the serial port): telemetry on the `audio/.../status` topics and the status of its audio chain on `chain`. Only what a node has measured goes out, and a simulated node marks it. Tried on a simulated node on a PC, against a real broker in CI; not on a board.
- The HTTPS stand-in of the test of `tools/send_update.py` accepts TLS 1.2 or newer only.
- README (eight languages): the number of automated tests is the one the CI of main runs.

## [0.0.3] - Secure web panel, broker link and package updates for the nodes

- A package sent to a node now arrives through the web panel (HTTPS, signed in), and the plain HTTP port 80 with `/status` and `/update` is gone. `tools/send_update.py` sends one from a computer and checks the certificate fingerprint first. `update_direct`, the signature and the newer version are still required.
- The address of the broker (`mqtt_uri`) is changed on the serial port only; the panel shows it.
- Web panel of a node over HTTPS, off by default (`set web_panel 1`): status, settings, pin map, change of password and restart, in eight languages. It needs a password set on the serial port (`panel password <secret>`); there is no factory password, and no request of it switches RF on. Tried on a simulated node on a PC; the server has not run on a board.
- Pin map of the board in a file (`pins_p4_eth.json`), the Ethernet, audio codec and card pins, all marked as not confirmed on a board.
- MQTT link for every node (`core/node_link.hpp`, ESP32 client in `firmware_base/esp`): capabilities, heartbeat and health reports, and orders answered with `ack`, `nack`, `done` or `failed`. An order is checked (topic, envelope, destination, time limit) and carried out once; no order switches RF on.
- The node connects only with TLS and an account unless `mqtt plaintext 1` or `mqtt anonymous 1` is set on the serial port (`mqtt ...`); the password is never printed. New setting `ntp_server`, empty by default, for the time of day.
- A simulated node built on a PC is tried in CI against a real broker with TLS, accounts and an access list. The ESP32 client has not run on a board.
- CodeQL workflow: newer pinned version of the CodeQL action.
- Serial console: a node can add its own commands, offered the lines that the common base does not know.
### Changed

- Project manifest: `evidence` is now `simulator`, from `tests/test_web_panel.cpp` and `tests/test_basics.cpp` (a simulated node, `ctest`). The maturity does not change; nothing has run on hardware.
- The project manifest and the texts of the README files (eight languages) describe what the repository does today in place of calling it a skeleton.

- README (eight languages): the quick facts give the number of automated tests. The list of repositories includes NEXUSWAVE-IOS.
- README in eight languages brought up to date with what is on `main`, generated from NEXUSWAVE-DOCS.

- Host tests of the update from a GitHub release when a request fails, the download is cut or damaged, or the release lacks a file: nothing is left to boot.
### Added

- Common base for every node (`firmware_base/core`): settings kept in two checked copies, identity and status as JSON, signed updates (Ed25519) by direct package or from GitHub releases, both off by default, and rollback of an image that is not confirmed. Tried only on a simulated node on a PC (`tests/test_basics.cpp`).
- ESP-IDF side of the base (`firmware_base/esp`, project in `firmware/`): settings in NVS, the two OTA slots and the GitHub requests. It has not run on a board.
- Signing tool for the maintainer (`tools/sign_firmware.mjs`) and a build workflow that packs the ESP32-P4 images unsigned. Description in `docs/NODE_BASICS.md`.
- Waveshare ESP32-P4-ETH: Ethernet through its IP101 PHY with DHCP or a fixed address, settings changed on the serial port (`core/console.hpp`), signed updates received on port 80 or taken from GitHub (both off by default), and one image per chip revision family. Steps to write the board in `docs/FLASHING.md`. Not tried on the board.

## [0.0.2] - First release

- README (eight languages): states the first working pieces of the portable core, the boot sequence and watchdog model among them, instead of calling the repository a bare skeleton.
- Boot sequence and watchdog model in the common base (`core/boot_sequence.hpp`): the phases follow a fixed order, a failed or overdue step ends in a final safe phase, too many failed boots in a row go straight to it, and the watchdog is inactive until started. It uses no timer or reset line. Its limits are read from `firmware_base/boot.config.json`, with host tests and a check that the file matches the defaults of the model and the base manifest.

- The project manifest states its level of evidence (`evidence`: `none`, nothing has been shown to work on a bench or in use) and whether the repository depends on hardware (`hardware_bound`: `true`).

- Host tests of the limits and failures of the command guard (expiry boundary, invalid and expired ids not remembered, the 32-id memory wrapping around, extreme times), the topic names and the health states.

- More host tests of the command guard: ids with a trailing line break or an embedded NUL are kept whole, the memory over several full turns, and the last millisecond before the largest deadline.

### Fixed

- `topic()` now returns an empty topic when the channel holds an MQTT wildcard (`+`, `#`) and when the node id or the channel holds a control character (line break, NUL, tab, DEL); before, such a channel built a topic that acted as a subscription filter.

### Changed

- The banner has the same composition as in the sister ecosystem: the emblem on the left, the name, the group and the technologies.
- The name and e-mail of the author are now in the file headers and in an author section of the README in the eight languages.
- The shared validator requires `evidence` and `hardware_bound` in the project manifest.
- The workflows use the newer pinned versions of the actions they call.

## [0.0.1]

- Repository skeleton: manifest, documentation in eight languages, shared checks and CI.
- Common embedded software for the nodes: first minimal structure with its tests.
