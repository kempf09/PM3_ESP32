# PM3 Health Bridge: design

Status: **approach A and the power plan are decided. Stage 0 is in progress.** Date: 2026-12-28. Updated: 2026-12-31.

Labels used in this document:

- **[Decided]** The owner said this.
- **[Proposed]** The author chose this. The owner can change it.
- **[Test]** Nobody has proved this on the real hardware. A test must settle it.

## 1. Purpose

The owner has a Concept2 rower with a PM3 monitor. The PM3 has no Bluetooth. A new PM5 monitor costs too much for this purpose.

This project adds a small box to the rower. The box reads the PM3 through its USB port. It sends each workout to the owner's iPhone, and the workout appears in Apple Health and Fitness.

## 2. Goals

1. A finished workout appears in Apple Health with the correct type, time, duration and distance. [Decided]
2. The iPhone shows live data during rowing. [Decided]
3. The box also saves the workout when the iPhone is not there. [Decided: "both" live data and a summary]
4. The box works without a wall socket. [Decided]
5. The final time and distance agree with the PM3 screen within 2 seconds and 2 metres. [Proposed]
6. The box is easy to live with: one button, and charging at most about once a month. [Proposed]

## 3. Not in version 1

- Other users, the App Store or a product case for sale. The first version is for the owner only. [Decided]
- Heart rate from watches or belts. The data format keeps a place for it. [Decided: on the agenda for later]
- ErgData and the Concept2 Logbook. ErgData needs a signature that other devices cannot create.
- Wi-Fi, a website, Strava, force curves, and control of the PM3 from the phone.
- Power from the rower's generator.

## 4. The result must never be

- A PM3 that stops, resets or loses a workout because of the box.
- A lost workout, or the same workout two times in Health.
- An unsafe battery.
- Secrets, Apple account data, email addresses or health data in the public repo.

## 5. Approaches

| | A. USB during the full workout | B. USB only at the end | C. Read the flywheel, not the PM3 |
|---|---|---|---|
| How | The box polls the PM3 and records each second | The box connects after rowing and reads the final values | The box counts flywheel pulses and calculates distance itself |
| Live data | Yes | No | Yes |
| Same numbers as the PM3 | Yes | Yes | Close, after calibration |
| Rowing hours on one 18650 (estimate) | about 31 | more than 100 | about 350 may be possible |
| Main problem | The box must also power the PM3 | "Just Row" clears its results when you press MENU, so they can be lost | More complex. The generator signal is about 15 V and needs isolation |

**Decided: A.** It is the owner's original idea, it gives live data, and it shows the same numbers as the PM3. B fails goal 2. C is the only approach that may reach 350 hours on one cell. It stays the fallback if charging becomes a problem. The Bluetooth, storage and iPhone parts are the same for A and C, so a later change does not waste that work.

## 6. How it works for the owner

1. Press the button on the box. The box starts and supplies 5 V to the PM3. The PM3 should also start. [Test]
2. Row as usual. If the app is open, it shows live data.
3. Finish. The box saves the workout and offers it by Bluetooth.
4. The app collects it, writes it to Health, and checks that it is there.
5. The box switches the PM3 supply off and sleeps.

If the iPhone is not there, the box keeps the workout until the next time that it is awake near the phone. If the box battery is empty, the PM3 works on its own D cells as before.

**Known limit:** if the owner forgets the button, the box does not record. Automatic start with a motion sensor is the first improvement after version 1.

## 7. Hardware

**Version 1: power bank** [Decided: the owner accepts a power bank or one 18650. Proposed: power bank]

```
USB power bank (10 000 mAh)
  |
  5 V ---+--- ESP32-S3 board, UART USB-C port or 5V pin
         |
         +--- 5 V switch (controlled by a GPIO) --- USB-A socket --- cable --- PM3 (USB-B)
                                                     D+ to GPIO20, D- to GPIO19
```

The power bank already contains the battery, charger, protection and 5 V supply. Nothing needs soldering near a lithium cell. Its button is the start button. Two things need a test:

- Many power banks switch off when the load is small. The box uses only about 75 mA at 5 V. The bank must stay on during a full workout. [Test]
- When the bank switches off, the ESP32 loses its clock. A small clock module with its own battery (DS3231) keeps the date. [Proposed]

**Version 2: one 18650**

```
protected 18650
  |
 fuse 2 A
  |
charger with power path, USB-C, 3.3 V buck -- 3.3 V -- RUN/FLASH switch -- ESP32-S3 board
  |                                                                          |
  +-- load output -- 5 V boost (enable from GPIO) -- USB-A socket -- cable -- PM3 (USB-B)
                                                      D+ to GPIO20, D- to GPIO19
```

- **Board:** the owner's ESP32-S3 dev board. Its module label says **N16R8**, not N16R16V. This is good: all its pins use 3.3 V. The N32R16V is a spare. [Decided]
  - It has two USB-C ports. Each port seems to feed the board's 5 V line through its own diode. There is no visible `USB-OTG` jumper. The native port therefore probably cannot supply 5 V to the PM3. [Test]
  - It has a 1117-type 3.3 V regulator and always-on LEDs. These use too much power for battery sleep if the board gets its power from 5 V.
- **Battery (version 2):** one branded, *protected* 18650 of about 3.5 Ah. [Decided]
- **Charger (version 2):** Adafruit 6092 or equal. It must have a power path. A simple TP4056 board with the load connected is not acceptable.
- **5 V supply (version 2):** Adafruit 4654 (TPS61023) or equal. Its enable input must fully disconnect the output. A pull-down keeps it off during reset and sleep.
- **PM3 connection:** a separate USB-A socket, not the board's own USB-C port. The box can then switch the 5 V supply, whatever the board does. The unused USB-C port is covered.
- **Button:** from an RTC GPIO to ground. Wakes the box.
- **Battery measurement:** 470 k / 470 k divider to an ADC1 pin. Low-battery warning near 3.4 V.
- **LED:** one small status LED, off during sleep. The board's power LED and RGB LED are removed or disconnected.
- **Pins to avoid:** 0, 3, 19, 20, 26-37, 45, 46, and 48 if it drives the RGB LED.
- **D cells stay in the PM3.** Never replace them with rechargeable cells while the box is in use.

Safety rules: charge with the owner present, not during rowing, between 0 and 45 °C. Use a closed case with cable strain relief, away from the seat, chain and flywheel. Check polarity with a meter before the first connection.

### Battery life

Usable energy per 3.5 Ah cell: 3.5 Ah x 3.6 V x 0.9 = 11.3 Wh.

| Case | Total power | Hours, 1 cell | Hours, 2 cells |
|---|---|---|---|
| Low | 0.18 W | 63 | 126 |
| Typical | 0.36 W | 31 | 63 |
| High | 0.96 W | 12 | 24 |

The owner first asked for 350 hours, and then accepted a smaller battery to start. [Decided]

**Time between charges** for 4 hours of rowing each week [Decided: 4 hours], in an assumed 7 sessions:

| Use in one week | One 18650 | Power bank |
|---|---|---|
| Rowing: 4 h | 1.44 Wh (0.36 W) | 1.50 Wh (0.375 W) |
| Awake after rowing: 7 x 5 min | 0.21 Wh | 0.22 Wh |
| Sleep and self-discharge | 0.33 Wh | about 0, because the bank switches off |
| **Total** | **1.98 Wh** | **1.72 Wh** |
| Usable energy | 11.3 Wh | about 31 Wh (10 000 mAh x 3.7 V x 0.85) |
| **Time between charges** | **about 6 weeks** | **about 18 weeks** |

The power bank figure uses 5 V directly: 0.20 W for the PM3 and 35 mA x 5 V = 0.175 W for the board. The PM3's USB current is the largest unknown. [Test]

**Low battery:** the box does not start a new workout if the battery cannot supply 2 more hours. It shows this on the LED. It then stays disconnected, and the PM3 works alone.

## 8. Firmware

ESP-IDF 6.1.x, C++, NimBLE, LittleFS. The raw `usb_host` driver is necessary, because Espressif's HID driver cannot send data the way that the PM3 expects. The build runs in GitHub Actions. The owner flashes a ready-made image, so the Mac needs no toolchain.

| Module | Job | Runs in PC tests |
|---|---|---|
| `csafe` | Build and read PM3 messages | Yes |
| `workout` | Find start, pause and end. Hold the last good values | Yes |
| `record` | Workout file format and checksum | Yes |
| `ftms_encode` | Live data in the standard Bluetooth format | Yes |
| `usb_pm` | USB connection to the PM3 | No |
| `ble` | Bluetooth services | No |
| `store` | Files in flash | No |
| `main` | Power, button, LED, sleep | No |

### PM3 rules

- Send only commands that *read*. Never send reset, idle, finish or set commands.
- One request at a time, at least 50 ms apart. Use report 2 (121 bytes), padded with zeros.
- Use the plain CSAFE time and distance (`A0`, `A1`) for the record. The Concept2 display values can count down in a goal workout.
- Read the workout state (`1A 8D`) with every sample. Do not use the CSAFE status byte to find the start or end.
- The PM3 cannot give old workouts or its clock through public commands. The box must record live.

### Workout rules

The PM3's own work time and distance are the truth. The box does not correct them. [Proposed]

- **Start:** the workout state is active, and time or distance increases.
- **Pause:** the PM3 work time does not increase for 6 seconds. The workout stays open. If the PM3 clock continues while the owner rests, this is not a pause.
- **Interval session:** one workout. Interval rests become pauses in Health. [Proposed]
- **End:** the first of these:
  1. State 10 to 13, or state 0 after an active state.
  2. Time or distance goes down, and the interval number did *not* change.
  3. No progress for 10 minutes, except during a planned interval rest.
- If time or distance goes down *and* the interval number changed, the box adds the new interval to the same workout. The real behaviour is unknown. [Test]
- **Never** replace good values with zeros at the end. Save the last good values.
- Ignore workouts that are both shorter than 1 minute and shorter than 100 m.

**Late start or interruption**

- If the box starts during a workout, it takes the PM3's current totals as correct. The start time is the current time minus the PM3's elapsed time. The samples before that point are missing.
- After a USB loss or a restart, the box continues the same file if the gap is shorter than 10 minutes and the PM3 values are equal or higher. It marks the gap. If not, it closes the old file and marks it incomplete.
- Incomplete workouts also go to Health. The app shows them as "incomplete". [Proposed]

### Storage

One file per workout: a header with a version, one 8-byte sample per second (distance, power, stroke rate, heart rate), then a summary and a checksum. The box writes a temporary file, saves it at least once a minute, and renames it at the end. After a power failure, it keeps the part that it has. Collected workouts stay until the space is necessary. The flash holds several hundred workouts.

### Bluetooth

- **Live:** standard Fitness Machine Service with Rower Data, once a second, open to all apps.
- **Saved workouts:** one private service with four commands: set time, list, fetch from an offset, and acknowledge. It requires pairing. An acknowledge can be repeated safely.
- **Dates:** the ESP32 has no real clock of its own. It stores its counter with each workout, and also the DS3231 time if that module is present. The phone sends the correct time at each connection, and the box calculates the dates. The date may be wrong by up to 15 minutes after one week without the phone. [Proposed, Test] If the battery was fully empty before a sync, the date is unknown and the app asks the owner.

### Sleep

- While a workout is open, the 5 V supply is always on.
- With no open workout, the box sleeps 5 minutes after the last button press, stroke or Bluetooth transfer. It advertises by Bluetooth during this time.
- If the owner leaves "Just Row" without pressing MENU, the box stays awake for up to 10 minutes, saves the workout, and offers it for 5 more minutes.
- Before sleep: save the workout, switch 5 V off, switch Bluetooth off.

## 9. iPhone app

SwiftUI, iOS 18 or later. GitHub Actions builds it, and the owner installs it with `xtool`. A throwaway test on 2026-12-28 proved this path: the app wrote a rowing workout to Health on the owner's iPhone.

**Screens**

```
+------------------+  +------------------+  +------------------+
| Live   connected |  | Workouts         |  | Settings         |
|      12:34       |  | 28 Dec  5000 m   |  | Weight     __ kg |
|     2 841 m      |  |   In Health      |  | Box: paired      |
|  2:13 /500 m     |  | 26 Dec  2000 m   |  | Battery     81 % |
|  24 spm   149 W  |  |   Waiting        |  | Health: allowed  |
+------------------+  +------------------+  | App ends in 5 d  |
                                            +------------------+
```

**Write to Health**

- Type: rowing, indoor. Distance, active energy and speed as samples every 10 seconds. Real pauses as events.
- The start and end times come from the box.
- Active energy (kcal) = (3.4416 x watts + 2.779 x body weight in kg) x hours. The PM3 shows *total* calories, so its number is usually higher. The app labels its number "active".
- The body weight stays on the iPhone.

**No loss and no duplicates**

1. Receive the workout, check the checksum, store it on the phone.
2. Look in Health for the workout's fixed ID (box ID + workout number). The box makes a new random box ID each time that its storage is erased, so an ID is never used again.
3. If it is not there, save it. Then look again.
4. Tell the box "collected" only after Health shows the workout.

Step 3 is necessary: developers report that since iOS 26.4, Health can return no workout and no error, although it saved nothing.

**Background:** the app asks iOS to connect when the box is near. This works only if the owner did not force-quit the app. It is a bonus. Opening the app must always collect all workouts.

**Free Apple account:** the app expires after 7 days, and the owner reinstalls it by cable. The app reminds the owner on day 5. Do not delete the app before a reinstall. The box keeps the workouts, so an expired app loses nothing. Automatic renewal through Wi-Fi may be possible. [Test]

## 10. Tests

- **PC tests in CI:** message format, checksum, scaling, workout rules (each start and end case), file recovery, date calculation, energy formula, and the app's packet decoder.
- **Recorded data:** the first real PM3 session is recorded and becomes test data.
- **Fake PM3 (QT Py RP2040):** build it only if tests with the real rower take too much time.
- **Real tests:** the lists below.

## 11. Order of work

Each stage ends with something that works. A failed gate stops the work and returns to this design.

**Stage 0: USB test on the real PM3 (throwaway).** Board powered from the Mac or a power bank, no battery yet.

| # | Test | If it fails |
|---|---|---|
| 1 | The PM3 puts no voltage on its own USB power pin. *Do this before the first connection.* | Stop. Change the power circuit first |
| 2 | The ESP32 reads the PM3's USB descriptors and first replies with firmware 311 | Stop. Consider a PM3 firmware update, then approach C |
| 3 | Record all values through MENU for Just Row, a finished 500 m, a stopped workout and intervals | Stop. Change the workout rules |
| 4 | Measure the PM3's 5 V current, idle and during rowing | Above 50 mA: calculate the battery life again and ask the owner |
| 5 | Connect and disconnect USB during Just Row. The PM3 keeps the workout | Continue. The box then connects only when no workout is open, and the cable needs a lock |
| 6 | 5 V starts a sleeping PM3 | Continue. The owner also presses a PM3 button |
| 7 | The power bank stays on for 30 minutes with the board and the PM3 connected | Continue. Use a bank with a low-current mode, or the 18650 version |

**Stage 1: record and live data.** Firmware with USB, workout rules, storage and live Bluetooth. *Done when* an existing fitness app shows live data, and a stored 500 m workout agrees with the PM3.

**Stage 2: app.** Collect, write to Health, acknowledge, live screen. *Done when* a workout rowed without the phone appears once in Health after the phone returns.

**Stage 3: box.** Version 1 with a power bank, 5 V switch, clock module and case. The 18650 version comes later, if the owner wants a smaller box. *Done when* the measured current gives the battery life that the owner accepted, and the box runs for two weeks of normal use.

**Later:** motion wake-up, heart rate, Apple Watch, Wi-Fi renewal of the app.

## 12. Repo rules

- The owner is the only author. Commits use the GitHub `noreply` address, with no assistant credit lines. [Decided]
- No secrets, API keys, email addresses, Apple IDs, device IDs, body weight or real workout dates. Remove them from recorded test data. [Decided for secrets, keys and addresses. Proposed for the rest]
- `esp32-concept2` has no licence. Do not copy its code.

## 13. Left to the builder

Exact GPIO numbers, UUIDs, byte layouts, task structure, retry times, LED patterns, screen details, file system settings, how the image is flashed, and the case design.

## 14. Sources

- Concept2 PM3 Communications Interface Definition, rev 0.07 (2004): https://pcrower.sourceforge.net/pm3.pdf
- Concept2 PM CSAFE Communication Definition, later revisions
- https://github.com/ygelfand/esp32-concept2 (study only)
- https://github.com/tijmenvangulik/ErgometerJS and https://github.com/antnardo/pm5-csafe
- https://github.com/JaapvanEkris/openrowingmonitor (flywheel signal of the RowErg)
- https://github.com/espressif/esp-usb (USB host behaviour)
- https://github.com/xtool-org/xtool
- Apple: HealthKit documentation, TN3115 (Bluetooth background rules), forum thread 825838 (missing workouts)

## 15. Decisions on 2026-12-31

1. **Power:** start with a power bank or one 18650. The USB approach stays.
2. **Weekly use:** about 4 hours.
3. **Other people:** only the owner uses the rower. The app can write workouts to Health without a question.
