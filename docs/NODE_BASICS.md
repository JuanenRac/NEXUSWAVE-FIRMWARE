# What every node has

The common base: settings that are kept, identity and status, signed updates and rollback. The portable part is in `firmware_base/core` and runs on a PC with a simulated node (`core/sim_platform.hpp`, `tests/test_basics.cpp`). The ESP32 part (`firmware_base/esp`) is for the Waveshare ESP32-P4-ETH; it is compiled by the build workflow and has not run on a board. How to write it to the board: `docs/FLASHING.md`.

## Settings

| Key | Default | Meaning |
|---|---|---|
| `node_id` | `node-1` | name of the node: letters, digits, `-` and `_`, up to 32 |
| `mqtt_uri` | empty | `mqtts://` or `mqtt://` address of the broker; empty: no link |
| `update_direct` | `0` | `1` accepts a signed package sent to the node through the web panel (needs `web_panel` 1 and the panel password) |
| `update_github` | `0` | `1` lets the node take the latest release of its repository |
| `github_owner` | `JuanenRac` | the GitHub account of the releases |
| `ip_address` | empty | fixed IPv4 address; empty asks by DHCP |
| `ip_netmask` | empty | netmask of the fixed address; without it DHCP is used |
| `ip_gateway` | empty | gateway of the fixed address |
| `ip_dns` | empty | DNS server with a fixed address; empty uses the gateway |
| `audio_listen` | `0` | `1` opens the audio port, on a node that receives audio |
| `audio_multicast` | empty | `1` / `0`: join the multicast group of the audio, or not |
| `audio_group`, `audio_group_b` | empty | groups of 239.0.0.0/8 of the two paths |
| `audio_redundancy` | empty | `1` / `0`: a second path with the same stream |
| `audio_rtcp` | empty | `1` / `0`: RTCP reports |
| `audio_ptp`, `audio_ptp_domain` | empty | `1` / `0`: follow a PTPv2 clock; its domain, 0 to 127 |
| `audio_link_offset_ms` | empty | fixed time from a sample's timestamp to its play, 0 is off; needs PTP |
| `audio_sap`, `audio_sap_session` | empty | `1` / `0`: take the description of the announced session of that name |
| `audio_jitter_stats` | empty | `1` / `0`: measure the jitter of the arrivals |
| `audio_link_align` | empty | `1` / `0`: with a link offset, steer by the playout time so that receivers are in step (empty: as the image was built) |

An empty value keeps what the image was built with. These keys are also in the web panel.
| `ntp_server` | empty | time server; empty: the node does not know the time of day |
| `web_panel` | `0` | `1` serves the web panel over HTTPS; it also needs a password |
| `panel_sim` | `1` | `0` stops the web panel from switching the simulation of a node |
| `power_control` | `0` | `1` takes power orders, on a node that controls a transmitter |
| `max_power_w` | `0` | the most a power order may ask for, in watts; `0`: none set and no order is taken |
| `power_schedule` | `0` | `1` lets a node that controls a transmitter follow its own power timetable, never above `max_power_w` |
| `power_slots` | empty | the timetable: `HH:MM=watts` separated by commas, at most 12 steps, each one valid until the next |
| `power_utc_offset_min` | `0` | minutes added to UTC for the local time of the timetable; summer time is not applied by itself |
| `power_fallback` | `link` | when the node takes the server as gone and its timetable may act: `link`, the link with the broker is lost; `silent`, no order of the server arrives |
| `power_fallback_delay_s` | `300` | how long that has to last, 60 to 86400 seconds |

They are kept twice, with a revision and a SHA-256. A save writes over the older copy, a damaged copy is ignored, and keys that an image does not know are ignored, so an older image still reads them after a rollback.

## MQTT link

With `mqtt_uri` set, the node connects to the broker, says that it is there and takes the orders of the server. The portable part is `core/node_link.hpp`; it needs `node_id` in lower case letters, digits and hyphens, and the node signs in with that id as its client id.

The node connects only with TLS and an account. On the serial port: `mqtt user <node_id>`, `mqtt password <secret>`, `mqtt ca` followed by the certificate of the installation in PEM (without it the public authorities are used) and `mqtt show`, which never prints the password. `mqtt plaintext 1` and `mqtt anonymous 1` each lift one requirement, for a bench network. These are kept apart from the settings, in NVS, which is not encrypted on this board: whoever holds the board can read the password.

| Topic under `nexuswave/<node_id>/` | Direction | Content |
|---|---|---|
| `node/capabilities/report` | node | the orders it takes, on each connection |
| `state/heartbeat` | node | every 10 s |
| `node/health/report` | node | every 30 s: status, uptime and what the node cannot do yet |
| `node/command` | server | one order |
| `node/command/result` | node | `ack`, `nack`, `done` or `failed`, with a reason |

An order is carried out only when it arrives on the node's own topic, is not retained, is a whole `node.command` envelope of the server for this node and has not expired; a repeated one is answered again and not carried out again. Every node takes `identify` and `restart`. No order switches RF on: a node without the means refuses `transmitter.start`, and without a clock it is refused as `no_clock`. The broker has to give each node only its own topics (`nexuswave/%u/#`).

The same link runs on a PC against a real broker with TLS and accounts (`tests/test_node_link_broker.py`); the ESP32 client has not run on a board.

## Signed update

An image travels with `<image>.sig.json` (schema `nexuswave-fw-update/1`: component, board, version, size, SHA-256 and an Ed25519 signature of `nexuswave-fw/1|component|board|version|size|sha256`). The public key is in `core/update_key.hpp`. Nothing is written before the signature holds; the component and the board must be those of the node and the version newer; the new image is chosen only when its size and hash match. No update starts while the running image is still to be confirmed, or while the node says it is not safe to restart.

A new image gets one boot: it is kept after its self-test, otherwise the bootloader goes back. The previous image can also be chosen on request.

From GitHub, only the release of the node's own repository is used, with `<component>-<version>-<board>-app.bin` and its `.sig.json`.

## Signing

The build workflow signs nothing. On the computer of the maintainer:

```
node tools/sign_firmware.mjs --key /path/outside/update_signing_ed25519.pem <image>
```

## Network and console

Ethernet through the IP101 PHY on RMII (MDC 31, MDIO 52, reset 51, 50 MHz clock into GPIO 50, TX_EN 49, TXD 34 and 35, CRS_DV 28, RXD 29 and 30, PHY address 1), from the schematic of the manufacturer. DHCP, or the fixed address of the settings; the `node_id` is the host name. There is no other discovery.

The settings are changed on the serial port (`core/console.hpp`). There, `status` gives the identity, the health and its messages, the address and the link with the server with the times it was lost; `readings` gives what the web panel shows; and `sim`, on a node with a simulation, lists its modes and `sim <mode>` switches one (nothing is kept after a restart). With `update_direct` on, the web panel takes a signed package; with `update_github` on, the node looks for a newer release by itself. A signed-in panel also asks for that look at once and says how it went. No image is taken while the node says that a restart would cut something.

### Recovery

A version that failed its self-test, or that a person went back from, is not taken again by the automatic look (`rolled_back_before`); `update github` on the serial port and the button of the panel still take it. When GitHub cannot be asked or the download fails, the next look is after 15 minutes, then twice as long each time, up to the usual period. With `update_direct` or `update_github` on, the panel can go back to the previous image after a confirmation; `revert` on the serial port does it without either. All of it is tried with tests on a PC, not on a board.

### Readings

Off by default. `mqtt readings <ms>` on the serial port (1000 to 60000, `0` switches it off) makes the node publish, once every period, what it has measured: a telemetry envelope on `audio/<mpx|source|processing>/status` (QoS 0, the topics NEXUSWAVE-MONITORING reads) and the status of its audio chain on `chain` (QoS 1, retained, the topic NEXUSWAVE-SERVER answers `GET /api/v1/chain` from). The chain status needs the clock (`ntp_server`). A node with nothing measured publishes nothing, and a node without a broker works as before. Tried on a simulated node only, not on a board.

A node with alarms publishes them as `node.alarm.event` (topic `node/alarm/event`) when they change, and gives the present state again after each connection. A node with a transmitter publishes its readings as `transmitter.status` (topic `transmitter/status`).

## Web panel

Off by default. It is switched on with `set web_panel 1` and needs a password, which only the serial port can set the first time: `panel password <secret>` (10 characters or more, 5 different ones, not the name of the node or a common word). No node leaves the factory with a password, and without one the panel shows and changes nothing. `panel show` says whether there is one and the SHA-256 of the certificate; `panel clear` removes it.

It is the only port the node serves: 443, over HTTPS with a certificate that the node makes for itself, so a browser warns the first time; compare the fingerprint. In it: the readings of the node (asked for again every 3 seconds; a value that comes from a simulation is shown under a warning that says so), status, health and the link with the server, the settings (used from the next start), a signed update when `update_direct` is on, a look for a newer release on GitHub when `update_github` is on, the change of password, the pin map and restart. The address of the broker (`mqtt_uri`) is shown and not changed there: only on the serial port, so that knowing the panel password is not enough to receive the password of the broker. A node with a simulation can have it switched on and off there (the signed-in administrator, `panel_sim`); it starts off and its values are marked as simulated. It has no order that switches RF on. A session ends after 15 minutes without use and when the password changes; after five wrong passwords the node makes everybody wait, longer each time, up to five minutes. The texts are in eight languages.

The password is kept as a salted PBKDF2-HMAC-SHA256 record. The private key of the certificate and that record are in NVS, which is not encrypted on this board.

The answers of the panel are in `core/web_panel.hpp` and are tried on a PC (`tests/test_web_panel.cpp`); the HTTPS server has been compiled and has not run on a board. To try it on one: flash, `panel password ...`, `set web_panel 1`, `reboot`, open `https://<address>/`, compare the fingerprint, sign in, change a setting, restart from the page and check that the setting holds.

The settings are grouped by area, with a name in eight languages, and the ones that are on or off are chosen from a list. A node may also give the panel functions of its own (`panel_controls` and `set_control` of `NodeApp`): they are shown in a section above the settings, used at once and served only to a signed-in session (`GET /api/controls`, `POST /api/control` with `name` and `value`). A function whose name ends in `_alarm` puts a warning on air: the page asks first, and the node refuses any value but `off` without `confirm: "yes"`.

## Pin map

`firmware_base/esp/nexuswave_platform/pins_p4_eth.json` lists the pins of the board with what each is for, where it was read and whether the firmware uses it. No pin is confirmed on a board. The audio codec and the card slot are listed; no image drives them yet.

## Self-test

A new image is kept when the settings can be stored and the Ethernet driver finds its PHY. A missing cable is not a failure.

## Not there yet

Nothing has been tried on real hardware. There is no discovery beyond the host name. The node has no plain HTTP port.
