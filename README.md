# Hockey for the UNA Watch

An activity app that tracks a hockey game or skate from your wrist:

- **Shifts:** how many, how long each one is, ice time against bench time.
- **Heart rate:** your live heart-rate zone, the peak and average HR of each shift, and how far it drops in the first minute on the bench ("recovery").
- **Periods and overtime:** you end each period, the game pauses for the intermission, and you start the next one. After the 3rd period the watch asks about overtime. The app records how long each period was and how many shifts it had.
- **Falls and hits:** big impacts while you're skating, sorted into falls and hits. A "hit" is any collision, accidental ones included. No checking needed.
- **Skating:** GPS distance, speed and top speed on outdoor rinks. This face only shows up once the watch has a GPS fix.
- **Calories:** estimated each second from your heart-rate zone and the weight in your watch profile (75 kg if none is set). They appear in the pause menu, the summary, games.csv and the FIT file.

The app is built from the UNA SDK's RunLVGL example.

## Installing

1. Connect the watch to your computer with its USB cable. It shows up as a USB drive.
2. Open the drive's `Apps` folder and make a new folder in it called `Hockey`.
3. Copy `Hockey_1.7.0.uapp` into `Apps/Hockey/`.
4. Eject the drive (on Windows, "Eject"; on a Mac, drag it to the Trash) and unplug the watch.
5. Restart the watch. Hockey should now be in your app list with a stick-and-puck icon.

This is a sideloaded build with its own app ID, so it can sit alongside anything from the app store.

## Using it

| Where | Button | What it does |
|---|---|---|
| Start screen | R1 | Start the game, or open History or Settings |
| Start screen | L1 / L2 | Move between Start, History and Settings |
| History | L1 / L2, then R1 | Pick a saved game and open its summary. R2 goes back |
| During the game | L1 / L2 | Page through the faces: Shift, Game, Events, Skate (with GPS), Status |
| During the game | R1 | Pause and open the menu |
| During the game | Hold R1 or R2 (2 s) | **End the period.** A ring fills while you hold; let go early to cancel. A quick press of R1 still opens the pause menu, and a quick tap of R2 does nothing |
| Pause menu | L1 / L2, then R1 | Resume (or Start Period N), **End Period**, Summary, **Save & End** (hold R1), Discard (hold R1) |

**Periods**

1. At the end of a period, **hold R1 (or R2) for 2 seconds** on the game screen. (Or press R1 for the pause menu, choose **End Period** and press R1.) The clock stops and the watch shows the period's shifts and time.
2. The game stays paused through the intermission, so it isn't counted as game time or shifts. The pause menu's top item now reads **Start Period 2**. Press R1 on it at the next faceoff.
3. After the 3rd period, the watch asks **Overtime?** Pick **Start OT**, or **End Game** and hold R1 to save. After an overtime it asks again (OT 2, ...), for playoff games.

Forgot? If you sit on the bench longer than the **Break Alert** time (5 min by default) after playing a shift in the period, the watch buzzes twice and asks **Period over?** Pick **End Period**, or **Not Yet** (R2, or just ignore it for 20 seconds) to keep playing. It asks once per bench stay.

You never need to pause for whistles: the game clock is just your time on the ice and bench, and it doesn't have to match the rink clock.

**Faces**

- **Shift:** "On Ice" (cyan) or "Bench" with how long you've been there, your shift count, your heart rate, the game clock and the period (1, 2, 3, OT, OT 2...).
- **Game:** your heart-rate zone arc and bpm, your last shift's length, your last recovery (how many bpm your HR dropped in a minute on the bench), and your total ice time.
- **Events:** your average shift, falls, hits and shots.

The pause menu's top line cycles through shifts, ice time, average HR, falls/hits and calories.
- **Skate:** distance, speed and top speed. This face appears only after a GPS fix.
- **Status:** the clock, battery level, and GPS and heart-rate sensor status.

**History**

Pick **History** on the start screen to see your saved games, newest first, with the date, shifts and length. Press R1 on one to page through its summary, the same one you see after a game, titled with the game's date. The last 30 games are listed. History reads `games.csv`, so it includes games from before this feature. Older games show 0 shots and no Periods page, since those weren't recorded then.

**Shots**

A shot is an impact on the stick right after a fast wrist swing (over 500°/s), in the middle of a shift. It's the same signal the watch already uses to keep shots from counting as hits. Hard passes count too, since the watch can't tell a pass from a shot, and soft wrist shots or one-timers with little wind-up may be missed. Treat it as "shots and hard passes", and a rough number.

**Settings**

- **Shift Alert** (off, 30 s, 45 s, or 1:00 to 2:00 min in 15-second steps; default 45 s): the watch buzzes and beeps once when a shift runs past this long. It's a nudge to get off the ice.
- **Break Alert** (off, 3, 4, 5, 6 or 8 min; default 5 min): how long on the bench before the watch asks **Period over?** Set it a bit longer than your longest normal wait between shifts, and shorter than an intermission.
- **Impact Log** (on by default): writes every detected impact to `impacts2.csv` so the detection can be tuned. See below.
- **Phone Notif.:** off by default, so texts and calls from your phone don't pop up on the watch during a game. Turn it on if you want them.

When you save, the summary pages through Game, Shifts, Impacts (falls, hits, shots), Heart Rate, Skating and Periods. Skating only appears if GPS had a fix for at least half the game. Indoors, GPS can briefly lock onto bounced signals and report junk speeds, so the summary leaves distance and top speed out rather than show bad numbers.

## How detection works, and how to tune it

The app doesn't use GPS for shifts, so it works indoors. It reads the watch's accelerometer and gyroscope 100 times a second:

- **Shift start:** at least 6 of the last 8 seconds have skating-level motion. The shift is backdated to when the motion began.
- **Shift end:** no more than 3 active seconds in a 25-second window, so a faceoff or a whistle doesn't split a shift. The shift is then dated back to your last few seconds of steady motion, so grabbing a water bottle on the bench doesn't make it longer. Shifts under 15 s are thrown away.
- **Impacts:** every spike over 3.5 g is logged, but only ones in the middle of a shift can count. The first 4 s of a shift (stepping onto the ice) and the last 6 s (climbing over the boards and sitting down) don't count, nor does anything on the bench. The watch's shift edges can sit 20–35 s from when you actually cross the boards (standing at the door and catching your breath on the bench both read as motion), and climbing over hits the wrist as hard as a collision. So in each shift, the first hard impact within 40 s of the start and the last within 45 s of the end count as the climb over the boards. Because of that, falls and hits show up on the watch about a minute and a quarter late, or when the shift ends. Ones that come straight from a fast stick swing (over 500°/s: a shot or a pass) are `stick`.
  - **Fall:** a real impact (at least 6 g, or a hit of at least 8.5 g in the 5 s before: knocked down), plus either free fall before it or the wrist ending up turned at least 60° and staying turned for 0.8 s or going still for 0.7 s. A light jolt with the wrist turned (sitting down, leaning on the boards, changing grip) is logged as `turn` and not counted.
  - **Hit:** any other on-ice spike of at least 8.5 g. Lighter ones (hard stops, nudges, stick on the boards) are logged as `bump` and not counted. A big hit that knocks you down counts as a hit and a fall.
  - **Repeats:** for 8 s after a fall nothing else counts (that's you getting up), and for 8 s after a hit another hit doesn't count. These are logged as `repeat`.

**Tuned on three real games (December 2026).** Game 1 (indoor): the first version counted 20 falls and 51 hits. Game 2 (outdoor): 1.3.0 counted 9 falls and 9 hits for a game with 2 falls and about 5 hits; these rules count 2 and 5. Game 3: 1.5.0 counted 4 falls and 9 hits for a game with 1 fall and 1 hit, nearly all of the rest climbing over the boards; these rules count 2 and 3. More games will make it better. To help, plug the watch in and copy these files from `Apps/Hockey/`:

- `games.csv`: one line per saved game (date, shifts, ice time, average and longest shift, falls, hits, HR, recovery, distance, top speed, calories, shots, and each period as duration/shifts/ice time in seconds). History reads this file, so don't delete it if you want to keep your history.
- `impacts2.csv`: one line per detected impact, with the measurements behind its classification (`peak_g`, `pre_gyro_dps`, `free_fall_ms`, `still_ms`, `orient_held_ms`, `spike_ms`: how long it stayed over 3.5 g, `hr`: heart rate at the time, ...). Versions before 1.6.0 wrote `impacts.csv`, which stays as it was.
- `shifts.csv`: each shift's start and end in seconds into the game.

The `kind` column also shows `bump`, `turn` and `repeat`, and the `where` column says `ice` (counted), `edge` (getting on or off) or `bench`. `shifts.csv` lets each impact be matched to its shift. Send the files back along with what really happened, for example "3 falls and about 6 real hits in the second game". The numbers in `HockeyDetector::Config` (`Software/Libs/Header/HockeyDetector.hpp`) can then be adjusted.

## Good to know

- **Wear the watch snug on the wrist.** A loose watch adds jolts and misses shifts.
- **The FIT file is recorded as a "Generic" activity.** FIT has no hockey sport type. Time, heart rate, calories and GPS appear in the companion app as for any workout. Shifts, falls and hits are in `games.csv` and the activity's summary JSON.
- **GPS is for outdoor rinks.** Indoors you'll usually see no Skate face, and the summary drops speed and distance unless GPS covered at least half the game.
- **"Not enough memory" when starting?** The watch needs one free block of memory for the app. Restarting the watch before a game clears it. Since 1.2.0 the app is also about 20 KB smaller than 1.1.0.
- Holding a stick moves your wrist a lot, so bench time with heavy stick-tapping can occasionally count as activity. The 6-of-8-seconds rule is there to absorb that.

## Building from source

You need the UNA SDK and the Arm GNU toolchain (see the SDK's `Docs/sdk-setup.md`).

```bash
export UNA_SDK=/path/to/una-sdk
# Watch app -> Output/Hockey_<version>.uapp
cmake -G Ninja -S Software/Apps/Hockey-CMake -B build -DBUILD_VERSION=1.0.0
cmake --build build
# Unit tests (detector, CSV logs, calories)
cmake -S Tests -B build-tests -DCMAKE_BUILD_TYPE=Debug
cmake --build build-tests && ./build-tests/app-tests
# Desktop simulator, scripted run (the simulator can't fake motion, so shifts stay at 0)
cmake -S Software/Apps/LVGL-GUI/simulator -B Software/Apps/LVGL-GUI/simulator/build -G Ninja
cmake --build Software/Apps/LVGL-GUI/simulator/build
cd Software/Apps/LVGL-GUI/simulator/build/bin
./HockeySimulator --headless --script ../../smoke.txt --out /tmp/sim-out --fs-root /tmp/sim-fs
```

Screenshots from the simulator are in `Docs/screens/`.
