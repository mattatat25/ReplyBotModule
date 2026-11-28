# Tower firmware

This build targets **RAK3401 1W / RAK4631 with RAK13302**, PlatformIO environment
`rak3401-1watt`. Use it only for that hardware.

The source base is the non-revoked Meshtastic **2.8.2.d5f1619 Alpha**, commit
`d5f16191ca28b01b5024f590f04a67f25d66f1b1`. ReplyBot is compiled in and enabled.
This is custom firmware; merging this repository does not change stock Meshtastic downloads.

## Download

Open the successful **ReplyBot tests and firmware** GitHub Actions run for the
reviewed commit and download its `replybot-rak3401-1watt-2.8.2-…` artifact.
The bundle contains the app UF2, OTA DFU ZIP, `BUILD_INFO.json` and `SHA256SUMS`.
Check the board, both source commits, and checksum before flashing. Keep the
previous known-good custom firmware available for rollback.

For example, on Windows PowerShell:

```powershell
Get-FileHash .\firmware-rak3401-1watt-2.8.2.d5f1619.uf2 -Algorithm SHA256
```

Compare it with that file's entry in `SHA256SUMS`.

## Before the tower update

1. Export the node configuration, channels and security keys; keep the backup private.
2. Flash the exact UF2 to a matching bench node using its normal DFU bootloader.
3. Verify boot, firmware version and the site's existing region, modem preset,
   frequency slot, channels, role, telemetry and remote-admin access. Meshtastic
   2.8 changes identity and some defaults; check the resulting node ID/public key.
4. Test these cases over LoRa using a second node:

| Request | Expected reply |
| --- | --- |
| DM `/ping` | Identified DM; no public fallback |
| Primary `/ping`, sender key known | Identified DM |
| Primary `/ping`, sender key unknown | Identified Primary-channel reply |
| Secondary-channel broadcast `/ping` | No reply |
| `/PING`, `/hello`, `/test` | Same behavior as `/ping` |
| Normal text, `/pingpong` | No reply |
| Repeat DM within 15 seconds | No second reply |
| Repeat Primary command within 60 seconds | No second reply |

Reply format when the sender's name is known:

```text
🎙️ Mic Check for KF0WSS (!abcdef01): 2 Hops | RSSI -91 | SNR 7.5
```

The long name is preferred, then the short name, then only `!nodeID`. Names are
cached NodeInfo labels, not proof of a person's identity. RSSI/SNR describe the
packet received at the bot (the last RF hop for a relayed command).

5. Soak the bench node, power-cycle it, and verify it still replies and accepts
   remote admin. Use the same checked artifact for the tower. After installation,
   verify a real over-LoRa reply and remote admin before leaving the site.

Host tests and a successful firmware build do not prove radio interoperability.

## Build locally

Use a separate clean firmware checkout pinned to the commit above. Install the
firmware's `.github/actions/setup-base/requirements.txt`, then run:

```bash
python scripts/prepare_firmware.py /path/to/firmware
cd /path/to/firmware
mkdir -p release
./bin/build-nrf52.sh rak3401-1watt
```

`prepare_firmware.py` checks the pinned revision, copies all three module files
and enables ReplyBot in the target variant. Do not copy only the `.cpp` and `.h`;
`ReplyBotLogic.h` is also required.
