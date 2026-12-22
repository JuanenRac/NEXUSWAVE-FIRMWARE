# What every node has

The common base: settings that are kept, identity and status, signed updates and rollback. The portable part is in `firmware_base/core` and runs on a PC with a simulated node (`core/sim_platform.hpp`, `tests/test_basics.cpp`). The ESP32 part (`firmware_base/esp`) is compiled by the build workflow and has not run on a board.

## Settings

| Key | Default | Meaning |
|---|---|---|
| `node_id` | `node-1` | name of the node: letters, digits, `-` and `_`, up to 32 |
| `mqtt_uri` | empty | `mqtt://` or `mqtts://` address of the broker |
| `update_direct` | `0` | `1` accepts a signed package sent to the node |
| `update_github` | `0` | `1` lets the node take the latest release of its repository |
| `github_owner` | `JuanenRac` | the GitHub account of the releases |

They are kept twice, with a revision and a SHA-256. A save writes over the older copy, a damaged copy is ignored, and keys that an image does not know are ignored, so an older image still reads them after a rollback.

## Signed update

An image travels with `<image>.sig.json` (schema `nexuswave-fw-update/1`: component, board, version, size, SHA-256 and an Ed25519 signature of `nexuswave-fw/1|component|board|version|size|sha256`). The public key is in `core/update_key.hpp`. Nothing is written before the signature holds; the component and the board must be those of the node and the version newer; the new image is chosen only when its size and hash match. No update starts while the running image is still to be confirmed, or while the node says it is not safe to restart.

A new image gets one boot: it is kept after its self-test, otherwise the bootloader goes back. The previous image can also be chosen on request.

From GitHub, only the release of the node's own repository is used, with `<component>-<version>-<board>-app.bin` and its `.sig.json`.

## Signing

The build workflow signs nothing. On the computer of the maintainer:

```
node tools/sign_firmware.mjs --key /path/outside/update_signing_ed25519.pem <image>
```

## Not there yet

The board is not chosen, so no network is brought up and no port is opened: nothing on the node receives a package or asks GitHub until the board code calls the updater. There is no way yet to change the settings on a running node. The self-test covers only starting and the settings. Nothing has been tried on real hardware.
