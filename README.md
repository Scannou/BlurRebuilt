# Blur Rebuilt

This is the 2010 game **Blur**, by Bizarre Creations, brought up to date for modern PCs.

## What's new

The original game was a 32-bit executable using DirectX 9, and had numerous issues when framerate was allowed
to go over 60 FPS.
This project intends to solve all of that.

### DirectX 11

The original DirectX 9 renderer has been replaced with a DirectX 11 one. All shaders had to be recompiled
for the new API.

### HDR

Made possible by the switch to DX11, this version of the game supports real HDR.
On an HDR monitor with HDR turned on in Windows, the game will detect your display's peak brightness, and
headlights, neon, street lamps, power-ups and the sky will be able to shine brighter than the rest of the picture.
Menus and the HUD stay at normal brightness.

### Unlocked frame rate

The original game was designed around 60 fps, and some things (cars, cameras, audio, particles, menus, etc.)
misbehaved the farther you went above that.
This version runs with unlocked frame rate and everything behaves as expected.

### Decreased audio latency

The retail game had pretty noticeable audio latency, especially when audio quality was set to high.
This should now be fixed as well.

### Dynamic switching of input glyphs

Retail Blur doesn't show Xbox input hints when navigating the menus, even when the glyphs were there (they
are shown when joining a split screen game an other rare occasions).
We now feature dynamic switching of the on-screen glyphs as input is detected.

### Ultra widescreen support

The menus and race intro/outro have been fixed for ultra widescreen displays (tested on 32:9).

### 64-bit

The game is now a native 64-bit application.

## Online multiplayer support

Online multiplayer is supported via Amax Emu.
To set it up, unpack the Amax Emu client zip file into a folder called `amax_client_files`.
The rest of the setup is the same as described on [Amax Emu's instruction page](https://amax-emu.com/how_to_play).

## Requirements

- An installed copy of Blur for PC
- Windows 10 or 11, 64-bit
- A DirectX 11 graphics card
- [Microsoft Visual C++ Redistributable (x64)](https://aka.ms/vs/17/release/vc_redist.x64.exe)

## Installation

1. Copy `BlurRebuilt.exe`, `AmaxClientHost.exe` and the `fx11` folder into your Blur install folder. That's
   the one containing `Blur.exe`, usually `C:\Program Files (x86)\Activision\Blur(TM)`.
2. Run `BlurRebuilt.exe`.

Your original `Blur.exe` isn't affected, and you can keep using it.

Before your first race, back up `%APPDATA%\Bizarre Creations\Blur`. Your save is
stored there, and both versions of the game use it.

## Optional settings

These Windows environment variables are available if you want to adjust things:

| Variable | Effect |
|---|---|
| `BLUR_DX11_HDR=off` | Play in SDR even with Windows HDR on |
| `BLUR_DX11_HDR_PEAK_NITS=1000` | Set your display's peak brightness manually |
| `BLUR_DX11_HDR_PAPER_WHITE_NITS=200` | Set the brightness of menus and everyday surfaces |
| `BLUR2PC_FRAMELIMIT=120` | Cap the frame rate |

### BlurRebuilt.ini

Blur Rebuilt's own settings are in `%APPDATA%\Bizarre Creations\Blur\BlurRebuilt.ini`, next to your save. The game creates it on first start with every setting commented out; remove the `;` in front of a line to use it. Edit it while the game is closed; the race events settings are also picked up at the start of every race.

| Setting | Effect |
|---|---|
| `player_name=YourName` | Your name in LAN and offline games (up to 15 plain ASCII characters) |
| `speed_units=kmh` | Show speeds in km/h instead of mph (also in Options → Speed units) |
| `race_events_file=off` | Stop writing the race events file, or give a full file path to write it somewhere else |
| `race_events_udp=lights.local:5555` | Also send every race event as a UDP packet to that host and port as it happens. The host can be a name, an IP address or a broadcast address such as `192.168.1.255` |
| `audio_menu_buffer_ms=64` | Sound buffer in the menus, which stops gaps in the menu music (default 64 ms; 0 uses the race buffer) |
| `audio_buffer_ms=40` | Sound buffer in races, if sounds stutter there (default about 30 ms; longer means sounds play slightly later) |
| `wheel_log=1` | Steering wheel settings: see "Steering wheels" below (`wheel_device`, `wheel_steering`, `wheel_gas`, `wheel_brake`, `wheel_rotation`, `wheel_steering_lock`, `wheel_buttons`, `wheel_spring`, `wheel_damper`, `wheel=off`) |
| `server_mode=1` | Run this PC as a dedicated LAN server (see below), with `server_min_players`, `server_countdown`, `server_race1`…, `server_order`, `server_web_port` and `server_web_password` |

The environment variables `BLUR_RACE_EVENTS` and `BLUR_RACE_EVENTS_UDP` still work when the matching setting isn't in the file.

## Steering wheels

DirectInput steering wheels (for example Thrustmaster T300 or Moza R9) work as if they were an Xbox pad: steering is the left stick, gas and brake are the triggers, and the wheel's buttons and hat are pad buttons, so the pad's controls in Options apply. Plug the wheel in before starting the game. A pad still works at the same time.

- **Steering:** set `wheel_rotation` to the rotation set in the wheel's own software (default 900°) and `wheel_steering_lock` to how far you want to turn for full steering (default 360° lock to lock). The game's stick-shaped steering response is undone, so the car follows the wheel's angle. When the steering lock is smaller than the wheel's rotation, force feedback also stops the wheel there (a soft lock; `wheel_soft_lock=0` turns it off). For that stop to sit in the right place, `wheel_rotation` must match the wheel software. The car's own handling turns its wheels toward your input with a spring and speed-dependent limits, so small movements around the centre do little; `wheel_linearity` below 1 (for example 0.7) makes the centre quicker, and `wheel_deadzone` (percent, default 0) ignores small movements.
- **Pedals:** released is wherever a pedal rests when the game first reads it, so don't press them while the game starts.
- **Centering:** a spring and damper keep the wheel centred (`wheel_spring`, default 30, and `wheel_damper`, default 10). The 0–100 scale is squared, so 10 is 1% of the wheel's force and 30 is 9%, which keeps low values gentle on strong direct-drive bases; decimals work. There is no other force feedback yet.
- **Mapping:** `wheel_steering`, `wheel_gas` and `wheel_brake` take an axis (`X Y Z RX RY RZ S0 S1`; default X, Y and RZ), and `wheel_buttons` lists the pad button for wheel button 1, 2, 3 and so on, or sets single buttons as `number:button` (for example `5:Up 6:Right 7:Down 8:Left 24:Back 37:Start`). Pad buttons: `A B X Y LB RB LT RT LS RS Back Start Up Down Left Right`. The d-pad (`Up Down Left Right`) moves through menus; in races it does what the pad's d-pad does. Pad buttons do different things in each controller configuration in Options, so `wheel_actions` gives game actions directly, for example `wheel_actions=10:FireForward 9:FireBackward 5:SwitchPowerup 7:ChangeView RZ:Handbrake`: a wheel button number or a pedal axis, then `Handbrake`, `ChangeView`, `Fire`, `FireForward`, `FireBackward`, `Discard`, `SwitchPowerup` or `RearView`. A button with an action loses its default pad button.
- **Wheel models:** Moza wheels default to `1:A 2:B 3:X 4:Y 5:Up 6:Right 7:Down 8:Left 13:LB 14:RB 24:Back 37:Start` (their d-pad reports as buttons; 13 and 14 are the paddles). The Thrustmaster T300 defaults to a 1080° rotation, gas on S0 and brake on Y (T3PA pedals), the clutch pedal as handbrake, and `10:FireForward 9:FireBackward 5:SwitchPowerup 7:ChangeView 8:Discard`. Any setting above overrides these. `wheel_device` picks the wheel by part of its name when it isn't found on its own, and `wheel_pedals_device` reads pedals that are a separate USB device.
- **Finding axes and buttons:** with `wheel_log=1`, the game writes `wheel.log` next to `BlurRebuilt.ini`: every controller it finds, then each axis, button and hat as it moves.
- `wheel=off` ignores wheels.

## Racing alone on LAN

A LAN host can start a race with nobody else in the lobby. If AI is off, the host races 3 medium AI opponents and the lobby's AI settings change to match (except in Motor Mash, which has no AI). Team games still need other players.

## Dedicated LAN server

A spare PC can run the LAN game for everyone else: set `server_mode=1` in its `BlurRebuilt.ini` and start the game. It goes from the title screen to a hosted LAN custom race on its own, so nobody needs to sit at it, and it keeps running while minimised or in the background.

- **Starting races:** once `server_min_players` other players are in the lobby (default 1), it picks the next race and runs the lobby's countdown (`server_countdown`, default 60 seconds). Players see the countdown and can still use the garage. Anyone still in the garage or mod shop at zero gets up to 30 seconds more.
- **The server's own car:** it leaves each race at the green light the way an eliminated car does, then the server watches. It takes one player slot and is listed as eliminated in the results.
- **After a race:** the results screens move on by themselves, everyone returns to the lobby and the next countdown starts.
- **Races:** `server_race1` to `server_race32`, each `mode track laps class`, for example `server_race1=race random 2 A` or `server_race2=motormash random 3 any`. The mode is `race` or `motormash`; the track is a name from `server_tracks.txt` (the server writes it next to `BlurRebuilt.ini`) or `random`; laps are minutes for Motor Mash; the class is `A` to `E` or `any`. Without any `server_race` line, every race is a random track with the lobby's settings. `server_order=shuffle` plays them in random order.
- **Web page:** open `http://<server PC>:8080` from any device on the LAN. It shows the lobby, the countdown, the players and their state, the race events as they happen and the server's log. Its buttons start the race now or skip to the next one, and it edits the playlist and the settings above (saved to `BlurRebuilt.ini`). `server_web_port` changes the port (`0` turns the page off) and `server_web_password` asks for a password before any button works. Windows asks once whether to let the game through its firewall: allow it on private networks.
- **Log:** the server writes what it does to `server.log` next to `BlurRebuilt.ini`.

Keep one class across the races: when the class changes, players whose car doesn't fit must pick another before the race can start.

## Race events

LAN and online races write their events to `%APPDATA%\Bizarre Creations\Blur\race_events.jsonl`, one JSON object per line, so other tools can follow races. Events: `race_start`, `player`, `lap`, `overtake`, `powerup_hit`, `wreck`, `finish` (when each player finishes, with their finishing order and race time), `result` (every player's position and statistics) and `race_end`. Players are identified by `id`, which is the same on every PC (the `index` differs between PCs). Laps, overtakes, power-up hits and wrecks are logged for every player. Each PC works these out from its own view of the race, so two PCs can differ slightly on close moments; `result` lines are the same everywhere. A wreck says how its cause was found in `by`: `attacker` is the car the game credited with the wreck, `last_hit` is the car that last hit the wrecked one, `self` means nobody else was involved, and `unknown` means another PC's car was wrecked with no recent hit seen here. To wait for the game's credit, a wreck can be written up to a second after it happened; its `t` is still the moment of the wreck.

Your name in LAN and offline games is your Windows user name (your Linux user name under Proton). To use a different name, set `player_name` in `BlurRebuilt.ini`, or put a `username.txt` file next to `BlurRebuilt.exe` with the name on its first line. Names can use up to 15 plain ASCII characters.

## Intro videos

The intro videos don't play. The game goes straight to the title screen. That's expected.

## Changelog

<table>
  <tr>
  </tr>
   <td><strong>v1.9 (2026/11/23)</strong></td>
   <td>Fixed LAN functionality</td>
  </tr>
  </tr>
   <td><strong>v1.8 (2026/11/19)</strong></td>
   <td>Fixed after-race crashes<br>Fixed color corruption on AMD GPUs</td>
  </tr>
  </tr>
   <td><strong>v1.7 (2026/11/07)</strong></td>
   <td>Fixed error downloading data when trying to play online</td>
  </tr>
  </tr>
   <td><strong>v1.6 (2026/11/02)</strong></td>
   <td>Fixed an audio timing issue that could cause stuttering or repeating sound on some systems<br>Fixed release process to include previously missing Amax Emu client</td>
  </tr>
  <tr>
    <td><strong>v1.5 (2026/10/24)</strong></td>
    <td>More ultra widescreen fixes<br>Support for online multiplayer via Amax Emu</td>
  </tr>
  <tr>
    <td><strong>v1.4 (2026/10/23)</strong></td>
    <td>Fixed menus for ultra widescreen</td>
  </tr>
  <tr>
    <td><strong>v1.3 (2026/10/23)</strong></td>
    <td>Implemented dynamic switching of on-screen input glyphs</td>
  </tr>
  <tr>
    <td><strong>v1.2 (2026/10/22)</strong></td>
    <td>Decreased audio latency in high quality setting</td>
  </tr>
  <tr>
    <td><strong>v1.1 (2026/10/22)</strong></td>
    <td>Fix race HUD in ultra widescreen</td>
  </tr>
  <tr>
    <td><strong>v1.0 (2026/10/21)</strong></td>
    <td>Initial release</td>
  </tr>
</table>

## Comments

For comments and general discussion, go to https://www.reddit.com/r/BlurGame
