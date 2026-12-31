# PM3 USB test (throwaway)

This test shows if an ESP32-S3 can read a Concept2 PM3 through USB. It sends only commands that *read*. It does not reset, stop or change a workout.

## You need

- The ESP32-S3 board and a USB-C cable to the Mac
- A USB-A to USB-B cable ("printer cable") that you can cut. *Or* an uncut cable and a USB-A socket breakout
- A multimeter
- Jumper wires

Leave the D cells in the PM3.

## Wiring

| PM3 cable wire | Usual colour | Board pin |
|---|---|---|
| VBUS | red | `5V` |
| D- | white | `19` |
| D+ | green | `20` |
| GND | black | `G` |

Colours can be wrong. Check each wire with the multimeter (continuity) against the USB-B plug before you use it.

Use only the board's **UART** USB-C port. Leave the port marked **USB** empty. It uses the same pins as the PM3.

## Check before you connect

1. **PM3 only.** Connect the cut cable to the PM3 and to nothing else. Keep the bare wires apart. Switch the PM3 on. Measure DC voltage from red to black. *Correct: less than 0.5 V.* If it is higher, stop.
2. **Board only.** Connect the board to the Mac through the UART port. Measure from `5V` to `G`. *Correct: 4.4 V to 5.25 V.* If it is different, stop.
3. Disconnect the board from the Mac. Connect the four wires. Check that red and black are not connected to each other.

## Install the firmware

1. Download `pm3-usb-test` from the GitHub build and unzip it.
2. Disconnect the PM3 cable from the PM3. Connect the board's UART port to the Mac.
3. In Chrome, open https://espressif.github.io/esptool-js/ and select **Connect**.
4. Set the address to `0x0`, select `pm3-usb-test.bin`, and select **Program**.
5. Disconnect in the web page. Press **RESET** on the board.

If the connection fails: hold **BOOT**, press **RESET**, release **BOOT**, and try again.

## Record the test

Find the port:

    ls /dev/cu.*

Start the recording. Replace `PORT` with the name that you found:

    screen -L /dev/cu.PORT 115200

To stop, press `Ctrl-A`, then `K`, then `Y`. The recording is in `screenlog.0`.

Connect the cable to the PM3. Good result: `*** THE PM3 ANSWERS ***`.

Then do these steps and write down what the PM3 screen shows at each end:

1. Just Row for 1 to 2 minutes. Stop. Wait 10 seconds. Press MENU.
2. A 500 m workout to the end. Wait 10 seconds. Press MENU.
3. A 500 m workout. Stop at about 200 m. Press MENU.
4. Intervals: 2 x 1 minute with 30 seconds of rest. Press MENU.
5. Just Row past 200 m. Unplug the USB cable. Plug it in again. Does the PM3 keep the workout?
6. Let the PM3 go to sleep with USB unplugged. Plug USB in. Does it start?

**Current:** put the multimeter (mA range) between the red wire and the `5V` pin. Write down the value at rest and during rowing. If the PM3 stops answering, use the 10 A range. Remove the multimeter afterwards and put its leads back in the voltage sockets.

`R` lines are raw data. `D` lines are readable values. `-1` means that the PM3 did not send the value.
