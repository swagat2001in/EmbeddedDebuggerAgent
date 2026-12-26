# CreateDebuggerAgent

A self-learning debugging agent for microcontrollers. Claude Code controls a SEGGER J-Link probe, so it can debug firmware on a real board: set breakpoints, read registers and memory, and follow the firmware's log output.

This guide sets up the same bench from scratch, using an **Arduino Due** and a **J-Link EDU Mini**.

## Status

| Step | What it covers | State |
|---|---|---|
| 1. Bring up the bench | Build, flash, breakpoint, registers and log output, by hand | Done |
| 2. Connect the agent | Claude Code talks to the J-Link through `jlink-mcp` | Connected and finds the probe. Debugging the board through it is not tested yet. |
| 3. Build a bug set | 20 to 30 small programs with one planted bug each | Not started |
| 4. Define the debug loop | Reproduce, observe, guess the cause, test it, fix, reflash, verify | Not started |
| 5. Add learning | Keep a list of lessons, adding one only when its fix worked on the board | Not started |
| 6. Measure | Compare results on hidden bugs with and without the debugger and the lessons | Not started |
| 7. Expand | A second board, an RTOS, unattended runs | Not started |

The agent doesn't learn yet. That comes with step 5.

## What you need

**Hardware**

- Arduino Due (ATSAM3X8E chip, Cortex-M3, 512 KB flash, 96 KB RAM)
- SEGGER J-Link EDU Mini and its 10-pin ribbon cable
- Two USB cables, one for the Due and one for the J-Link

The J-Link EDU Mini is licensed for non-profit educational use only. For other work, use a commercial J-Link model.

**Software**

You also need a Claude account that can use Claude Code. These are the versions this guide was run with:

| Software | Version |
|---|---|
| Ubuntu (64-bit x86) | 26.04.1 LTS |
| SEGGER J-Link software | V10.16 |
| `arduino-cli` | 1.6.1 |
| Arduino SAM core (`arduino:sam`) | 1.6.12 |
| `gdb-multiarch` | 17.1 |
| Node.js | 22.22.1 (`jlink-mcp` needs 18 or newer) |
| `jlink-mcp` | 0.8.0 |
| Claude Code | 2.1.358 |

## Part 1: Bring up the bench

### 1.1 Install the tools

Run these in a normal terminal, because `sudo` asks for your password.

**System packages**

```bash
sudo apt update
sudo apt install git curl gdb-multiarch picocom netcat-openbsd nodejs npm
sudo usermod -aG dialout $USER
```

The last command gives you access to the Due's serial port. It takes effect after you log out and back in.

**Arduino command line tool and Due support**

```bash
mkdir -p ~/.local/bin
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | BINDIR=$HOME/.local/bin sh
```

Log out and back in, then run:

```bash
arduino-cli core update-index
arduino-cli core install arduino:sam
```

**J-Link software**

1. Open the [J-Link download page](https://www.segger.com/downloads/jlink/) and accept SEGGER's terms.
2. Download the **Linux 64-bit DEB Installer**.
3. Install it, changing the file name if your version is different:

   ```bash
   sudo apt install ~/Downloads/JLink_Linux_V1016_x86_64.deb
   ```

4. If the J-Link was already plugged in, unplug it and plug it back in.

**RTT library**

RTT is SEGGER's way of sending log text through the debug probe, with no serial cable.

```bash
git clone --depth 1 https://github.com/SEGGERMicro/RTT.git /tmp/rtt
mkdir -p ~/Arduino/libraries/SEGGER_RTT
cp /tmp/rtt/RTT/* /tmp/rtt/Config/*.h ~/Arduino/libraries/SEGGER_RTT/
```

**Claude Code**

Follow the [Claude Code setup page](https://code.claude.com/docs/en/setup), then run `claude` once to sign in.

### 1.2 Get this project

```bash
git clone https://github.com/swagat2001in/EmbeddedDebuggerAgent.git ~/CreateDebuggerAgent
cd ~/CreateDebuggerAgent
```

Run every later command from this folder.

### 1.3 Connect the hardware

1. Connect the J-Link's ribbon cable to the Due's 10-pin **JTAG** header. Match pin 1 on both ends.
2. Connect the Due's **Programming** USB port (the one next to the power socket) to the PC. This also powers the board.
3. Connect the J-Link to the PC.

### 1.4 Check the connection

```bash
JLinkExe -device ATSAM3X8E -if SWD -speed 4000 -autoconnect 1
```

If it offers to update the probe's firmware, accept. Look for these in the output:

- `VTref` close to 3.3 V
- `Cortex-M3 identified`

Type `exit` to leave. Always close this program before you go on, because it holds the port used for log output.

### 1.5 Build the test program

[`firmware/hello_rtt`](firmware/hello_rtt/hello_rtt.ino) blinks the Due's LED and sends a counter over RTT every half second.

```bash
arduino-cli compile --fqbn arduino:sam:arduino_due_x_dbg \
  --build-property "compiler.c.extra_flags=-Og" \
  --build-property "compiler.cpp.extra_flags=-Og" \
  --output-dir build/hello_rtt firmware/hello_rtt
```

Expected: `Sketch uses 13184 bytes (2%) of program storage space.`

The `-Og` flags matter. Arduino normally optimises for size, which makes stepping through code and reading variables unreliable.

### 1.6 Flash it

> **This replaces the program on the Due.** To keep a copy of the current one, run this first:
>
> ```bash
> mkdir -p build
> cat > build/backup.jlink <<EOF
> connect
> savebin $PWD/build/due_flash_before.bin 0x80000 0x80000
> exit
> EOF
> JLinkExe -device ATSAM3X8E -if SWD -speed 4000 -autoconnect 1 -NoGui 1 -ExitOnError 1 -CommandFile build/backup.jlink
> ```

```bash
cat > build/flash.jlink <<EOF
h
loadfile $PWD/build/hello_rtt/hello_rtt.ino.elf
r
g
exit
EOF
JLinkExe -device ATSAM3X8E -if SWD -speed 4000 -autoconnect 1 -NoGui 1 -ExitOnError 1 -CommandFile build/flash.jlink
```

Expected: `O.K.` after the `loadfile` line. The LED marked **L** then changes state every half second.

If the board already holds this exact program, J-Link says `Skipped. Contents already match` and writes nothing. That is fine.

### 1.7 Check the debugger and log output

This needs three terminals, all in the project folder.

**Terminal 1:** start the debug server and leave it running.

```bash
JLinkGDBServerCLExe -device ATSAM3X8E -if SWD -speed 4000 -port 2331 -nogui -singlerun -strict
```

**Terminal 2:** once terminal 1 says `Waiting for GDB connection...`, start listening for log output.

```bash
nc localhost 19021
```

**Terminal 3:** stop at a breakpoint, read some values, step, then let the program run for five seconds.

```bash
cat > build/check.gdb <<'EOF'
set pagination off
set confirm off
target remote localhost:2331
monitor reset
tbreak loop
continue
backtrace
info registers pc sp lr
print tick
next
next
monitor go
shell sleep 5
monitor halt
print tick
monitor go
disconnect
quit
EOF
gdb-multiarch -q -batch -x build/check.gdb build/hello_rtt/hello_rtt.ino.elf
```

| Check | Expected result |
|---|---|
| Breakpoint | Stops in `loop ()` at `hello_rtt.ino:13` |
| Call stack | `loop ()`, called from `main ()` |
| Registers | `pc` is inside `loop()`, at about `0x80166` |
| Variable | `tick` is 0 at first, then about 11 after five seconds |
| Log output (terminal 2) | `hello from Arduino Due`, then `tick 0`, `tick 1` and so on |

Terminal 2 may first show a few `tick` lines from before the reset. The count then starts again from `hello from Arduino Due`.

The debug server stops by itself when GDB disconnects. If all five checks pass, the bench works.

## Part 2: Connect the agent

### 2.1 Add the J-Link server to Claude Code

[`jlink-mcp`](https://github.com/Klievan/jlink-mcp) is a third-party, open source (MIT) server that gives Claude Code tools for the J-Link. Run this once, in the project folder:

```bash
claude mcp add jlink -e JLINK_DEVICE=ATSAM3X8E -e JLINK_INTERFACE=SWD -e GDB_PATH=gdb-multiarch -e SVD_PATH=$PWD/svd/ATSAM3X8E.svd -- npx -y jlink-mcp@0.8.0
```

| Setting | Why it is needed |
|---|---|
| Name `jlink` | The approval rules in 2.2 depend on this exact name |
| `JLINK_DEVICE`, `JLINK_INTERFACE` | Tell the probe which chip it is connected to, and how |
| `GDB_PATH` | The default is `arm-none-eabi-gdb`, which this guide doesn't use |
| `SVD_PATH` | The chip's register map, so the agent can read peripheral registers by name |

This is saved in your own Claude Code settings, not in the project, so each person has to run it.

### 2.2 Check the approval rules

[`.claude/settings.json`](.claude/settings.json) makes Claude Code ask you before it uses any of these:

| Tool or command | What it can do |
|---|---|
| `flash`, `gdb_load` | Write firmware to the board |
| `erase` | Wipe the flash |
| `write_memory` | Change memory or registers |
| `gdb_command`, `probe_command` | Run any raw command, including all of the above |
| `JLinkExe`, `JLinkGDBServerCLExe`, `gdb-multiarch` in the shell | The same, without going through the `jlink` tools |

Two things to know:

- You are also asked about harmless actions, such as printing a variable with `gdb_command`.
- The shell rules match the command as it is normally typed. They miss a full path (`/usr/bin/JLinkExe`), a command inside a script, and other ways to flash the board, such as `arduino-cli upload`. Treat them as a reminder, not a lock.

### 2.3 Start the agent and test it

1. Close `JLinkExe` and any debug server that is still running.
2. Start Claude Code in the project folder:

   ```bash
   claude
   ```

3. Type `/mcp`. `jlink` should show as connected. The first start downloads the package, so if it shows as failed, reconnect it from the same menu.
4. Ask:

   > Use the jlink tools to list the connected probes and check the setup. Don't flash or erase anything.

Expected: it finds one **J-Link EDU Mini**, the device is `ATSAM3X8E`, and the setup check says **Ready to debug**. It also notes that `JLINK_RTT_ADDR` isn't set and no ELF is loaded. Both are fine at this point.

This is as far as the project has been tested.

### 2.4 Next: repeat the bench checks through the agent

This step has not been run yet. The plan is to ask:

> Using only the jlink tools, connect with `gdb_connect` and the ELF file `build/hello_rtt/hello_rtt.ino.elf`. Stop at `loop()`, show the call stack, the registers and the value of `tick`, then resume and read the RTT output. Don't flash or erase anything.

The results should match the table in 1.7, and `gdb_command` should ask for your approval.

## Troubleshooting

| Problem | Cause and fix |
|---|---|
| `lsusb` shows the EDU Mini as "J-Link PLUS" | The USB label is misleading. Trust the model name that `JLinkExe` prints. |
| `VTref` is 0 V | The Due has no power, or the ribbon cable is loose or the wrong way round. |
| Arduino's own GDB fails with `libncurses.so.5` missing | It needs an old library. Use `gdb-multiarch`. |
| The program doesn't start, and `pc` is around `0x0010xxxx` | The chip is running its built-in bootloader, because the flash is empty or the **ERASE** button was pressed. Flash again as in 1.6. J-Link also sets the chip to start from flash. |
| No log output on port 19021 | Another J-Link program is probably open. Close it and start 1.7 again. |
| `Permission denied` on `/dev/ttyACM0` | Log out and back in after the `usermod` command. You only need this port for serial, not for J-Link or RTT. |
| `MCP server jlink already exists` | It has already been added. Check it with `claude mcp get jlink`. To change it, run `claude mcp remove jlink` and add it again. |

**Never set the chip's security bit (GPNVM bit 0).** It blocks the debugger from the flash until you erase the whole chip with the **ERASE** button.

## Project files

| Path | Purpose |
|---|---|
| `firmware/hello_rtt/` | Test program for the bench |
| `firmware/BlinkLED/Blink/` | Arduino's [Blink example](https://docs.arduino.cc/built-in-examples/basics/Blink/), one second on and one second off |
| `firmware/BlinkLED/blink_c/` | Blink in C without the Arduino libraries, from [bare-metal-sam3x](https://github.com/bobc/bare-metal-sam3x) (MIT), changed to turn off the watchdog |
| `firmware/Heartbeat-LED/` | Heartbeat blink, using [Arduino-Heartbeat-LED](https://github.com/ThomasGravekamp/Arduino-Heartbeat-LED) (MIT) |
| `svd/ATSAM3X8E.svd` | Register map for the chip, from [cmsis-svd-data](https://github.com/cmsis-svd/cmsis-svd-data/tree/main/data/Atmel) |
| `.claude/settings.json` | Approval rules for the agent |
| `build/` | Generated files, not kept in git |
