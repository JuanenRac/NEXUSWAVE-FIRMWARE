# Changelog

## [Unreleased]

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
