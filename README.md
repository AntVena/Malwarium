# Malwarium 🦠

**Raise malware as a pet.**

<p align="center">
  <a href="https://antvena.github.io/Malwarium/play/"><img src="docs/media/screens/combat.png" width="320" alt="A Malwarium battle, linking to the browser demo"></a>
</p>
<h3 align="center"><a href="https://antvena.github.io/Malwarium/play/">▶ Play the demo in your browser</a></h3>
<p align="center"><sub>The real firmware running in a tab, with a pet already raised. No hardware needed.</sub></p>

Malwarium is a handheld virtual pet for a little ESP32 gadget: think Tamagotchi, but
you're a hacker and the "pet" is a computer virus you've caught and tamed. You hatch a
sealed egg, then raise the creature inside through four life stages by **feeding it,
keeping it de-fragmented, and keeping it happy**. Raise it kindly and it grows into a
well-behaved daemon; neglect it and it turns into something nastier. Take it exploring
"the 'net," pick fights with wild malbeasts, earn Bits, and fill out an in-device wiki of
every creature you discover.

It runs on a real piece of hardware you flash yourself. This page gets you from *"I just
found this sweet project"* to *"there's an egg-like-thing wobbling on my screen"*. No firmware experience assumed.

> **The lingo:** a **Malwarium** is the device (a containment habitat) · a **malbeast** is
> a wild creature out in **the 'net** · **petware** is what happens when a virus is raised
> in a loving home and taught the difference between friend and food. 
> Hey, **your** Bits are safe at least. 

---

## What it looks like

Real screens, straight off the 240×240 display, or skip the pictures and
**[play it in your browser](https://antvena.github.io/Malwarium/play/)**:

<table>
<tr>
<td align="center"><img src="docs/media/screens/carousel.png" width="200" alt="Idle pet with the menu"><br><sub><b>Meet your pet.</b> Eight menus ring the canvas; a <b>!</b> marks the one it needs.</sub></td>
<td align="center"><img src="docs/media/screens/vitals.png" width="200" alt="Vitals gauges"><br><sub><b>Keep it alive.</b> Fed · Frag · Happy.</sub></td>
<td align="center"><img src="docs/media/screens/combat.png" width="200" alt="Combat"><br><sub><b>Pick fights.</b> Battles resolve a round at a time.</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/media/screens/lockout.png" width="200" alt="System lockout crisis"><br><sub><b>Crises hit.</b> Feed it before the timer runs out.</sub></td>
<td align="center"><img src="docs/media/screens/evolve.png" width="200" alt="Evolution"><br><sub><b>It grows up.</b> Four life stages.</sub></td>
<td align="center"><img src="docs/media/screens/daemon-bad.png" width="200" alt="A bad-branch daemon"><br><sub><b>...for better or worse.</b> Neglect has a look.</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/media/screens/hacker.png" width="200" alt="The Hacker face"><br><sub><b>You have a face too.</b> A+C flips to your operator profile.</sub></td>
<td align="center"><img src="docs/media/screens/radio.png" width="200" alt="The radio screen"><br><sub><b>The radio is yours.</b> Nothing transmits unasked.</sub></td>
<td align="center"><img src="docs/media/screens/updates.png" width="200" alt="The updates screen"><br><sub><b>It updates itself.</b> Over your Wi-Fi, if you say so.</sub></td>
</tr>
</table>

**Minigames**. Hatch games, maintenance games, a quote board and a memory game, all playable
for Bits from the GAMES arcade. A harder dial pays more, and whichever cabinet is marked HOT
pays a cache when you win it. Every win finds your pet a treat, and every pet has a favourite
cabinet to discover:

<table>
<tr>
<td align="center"><img src="docs/media/screens/firewall.png" width="200" alt="The FIREWALL minigame"><br><sub><b>Wall them off.</b> FIREWALL. An AV scan you play, against intruders you call by building.</sub></td>
<td align="center"><img src="docs/media/screens/fragger.png" width="200" alt="The FRAGGER minigame"><br><sub><b>Shoot the fragments.</b> FRAGGER. A defrag you play, catching the files.</sub></td>
<td align="center"><img src="docs/media/screens/decryptogram.png" width="200" alt="The Decryptogram quote board"><br><sub><b>Crack a quote.</b> The Decryptogram, one letter at a time.</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/media/screens/disk-decryption.png" width="200" alt="The Disk Decryption minigame"><br><sub><b>Brute-force the key.</b> Disk Decryption. A Ransomware egg's hatch game.</sub></td>
<td align="center"><img src="docs/media/screens/clutch-pick.png" width="200" alt="The Clutch Pick minigame, Spot the Phish"><br><sub><b>Spot the phish.</b> Clutch Pick, only the live egg twitches.</sub></td>
<td align="center"><img src="docs/media/screens/isolation.png" width="200" alt="The Isolation Protocol minigame"><br><sub><b>Stay uncaught.</b> Isolation Protocol. A Worm egg's hatch game.</sub></td>
</tr>
</table>

---

## What you'll need

### The board: one specific one

> ### Waveshare **ESP32-S3-LCD-1.54**
> **<https://www.waveshare.com/esp32-s3-lcd-1.54.htm>** · SKU **33866** or **33867**
>
> The **Touch** variant (SKU **33868** / **33869**) also works. Malwarium ignores the
> touchscreen.

**This is the only board Malwarium runs on today**, and that's worth knowing before you spend money.
It is not general "an ESP32 project" you can point at a spare dev board: At this time, the firmware
has exactly one hardware definition compiled into it, and the screen, the three buttons, the SD slot
and the battery latch are all wired to specific pins on *this* board. On anything else you'd get a
dark screen at best. You need the 16MB flash: the layout is two 7.5MB update slots plus a save area,
which doesn't fit on the 8MB boards. If you think you've found another board that meets the hardware
requirements be sure to let us know! Chances are good that we'll add support. That support just
doesn't exist *right now*.

**Got one already and want to check it's the right one?** It should have all of these:

| | |
|---|---|
| **Screen** | 1.54 inch, **square**, 240×240: about the size of a large postage stamp |
| **Buttons** | **three**, in a row along one edge |
| **Port** | **USB-C** |
| **Storage** | a **microSD (TF) card slot** |
| **Battery** | a tiny 2-pin white **MX1.25** socket for a 3.7V LiPo |

If yours has a different screen size, two buttons, micro-USB, or no card slot, it's a
different board and this firmware won't run on it.

### Everything else

- A **USB-C cable that carries data.** This trips more people up than anything else on this
  page: a lot of cables sold with phones and battery packs are charge-only, and they look
  identical. If the flasher can't see your board, this is the first thing to swap.
- **Chrome or Edge, on a computer.** That's the whole software list: no toolchain, no Python, no
  command line. Safari, Firefox and phone browsers can't talk to USB. No Chrome just means some
  manual non-browser-based installation.

**Optional, and you can add both later:**

- A **microSD card**, any size, formatted **FAT32**. The device plays without one. The
  card holds the in-device wiki (the "'Pedia") and any `.pcap` captures, and the device
  can fill it over Wi-Fi by itself once you slot one in.
- A **3.7V LiPo battery** to run it untethered. USB power is fine to start with.

> **Already have a working Malwarium and just want the newest build?** Skip all of this:
> the device updates itself over Wi-Fi. [See *Updates*](#updates).

---

## Getting started

<p align="center"><img src="docs/media/flash/flasher.png" width="620" alt="The browser flasher"></p>

### Flash it from your browser: **<https://antvena.github.io/Malwarium/flash/>**

Open that in **Chrome or Edge on a computer** and it writes a whole working device down the
cable: bootloader, partition table and firmware. Nothing to install, nothing to clone.
Start to finish it's about five minutes, most of it waiting.

**1. Hold down the leftmost button (A), and keep holding it while you plug the USB-C cable
in.** Hold a second or two after the cable is seated, then let go.

> **Nothing appears to happen, and the screen stays dark. That is exactly right**: don't
> keep pressing things. Button A doubles as the chip's "listen to the cable" switch, so
> holding it tells the board to wait for the flasher instead of starting the game. A brand
> new board has nothing to show you anyway.

**2. Click CONNECT on the page**, and pick your board from the list your browser pops up.

> Not sure which entry is yours? It'll usually say something like *USB JTAG/serial debug
> unit* or *USB Serial*. If the list is empty or yours isn't in it, click **MY DEVICE
> ISN'T LISTED** on the page: that widens the filter and shows everything.

**3. Click FLASH.** A progress bar fills as it writes, and the page tells you which of the
pieces it's on. **A couple of minutes is normal**: it's writing about 2MB down a serial
line. Don't unplug it, and don't worry when it pauses.

**4. It reboots itself, and your screen lights up with a wobbling egg.**

That's it: you're running your very own shiny new state-of-the-*start*… **Malwarium**. We
pray you're more benevolent than your charges.

Flashing a device that already has a pet on it? A normal flash leaves the save partition
alone, so your pet is still there when it reboots. (There's an **ERASE** option if you
*do* want a clean slate.)

> **The browser can't see the board?** In order of how often it's the answer: **the cable
> doesn't carry data** (try a different one. This is the usual culprit); **A wasn't held
> down *before* the cable went in** (unplug, hold A, plug back in); the port picker is
> filtered (**MY DEVICE ISN'T LISTED**); or something else already has the port open, like
> a serial monitor or the Arduino IDE. If you're in Safari or Firefox, that's the reason:
> those can't talk to USB at all.

### Adding the wiki (optional, any time later)

The flasher writes the device's own flash: bootloader, partitions, firmware. The in-device
wiki lives on the **microSD card**, so if you have one, there's one more step. **The device
does it for you:**

1. Slot the card in and get it formatted. You can tick **ALSO FORMAT THE SD CARD** on the
   flasher page, or use **CFG → DEVICE → FORMAT SD** on the device. Either one erases the
   card and sets it up as FAT32, so you don't need a computer's card reader or formatter. A
   card you've already formatted FAT32 yourself works as it is.
2. Give the device your Wi-Fi once: turn on **CFG → RADIO → PEDIA AP**, scan the setup QR with your phone, and
   type your password into the page it serves. ([*Updates*](#updates) has the detail.)
3. **CFG → UPDATES → CHECK NOW.** It'll offer you the 'Pedia site and install it.

You don't have to type an address anywhere: the device already knows where its releases
are published. No computer, no cable, no toolchain.

(Prefer to load the card from your computer instead? That's the manual route below.)

---

<details>
<summary><b>🔧 The manual way: build it from source yourself (click to expand)</b></summary>

<br>

**You don't need any of this to play.** It's here for the people who'd rather read the
process than trust a web page with their USB port, and for anyone who wants to change the
code. It does the same job as the flasher, plus it loads the SD card directly from your
computer instead of leaving that to the device.

Everything below shows the command for **macOS/Linux** first, then the **Windows**
(PowerShell) equivalent. Pick your side and ignore the other.

You'll need, on top of the hardware above: a **microSD card** ⚠️ (**it gets completely
erased**, so use a blank one or one you don't mind wiping) and an **SD card reader** for
your computer.

#### Step 1: Install the tools

You need Python 3, then two things installed through it: **PlatformIO** (does the actual
flashing) and **pyserial** (lets the setup script read status back from the device).

First check whether you already have Python:

```bash
python3 --version
```

If that prints a version (3.8 or newer), you're set. If it says "command not found,"
install Python from <https://www.python.org/downloads/> and run it again.

Now install PlatformIO and pyserial:

```bash
# macOS / Linux
python3 -m pip install --upgrade platformio pyserial
```

```powershell
# Windows (PowerShell)
python -m pip install --upgrade platformio pyserial
```

That gives you a `pio` command. Confirm it's there:

```bash
pio --version
```

> **"pio: command not found"?** pip installed it somewhere not on your PATH. The quickest
> fix is to run it as `python3 -m platformio` instead of `pio`, or follow PlatformIO's
> installer guide at <https://docs.platformio.org/en/latest/core/installation/>.

You'll also need **git** to download the project. Check with `git --version`; if it's
missing, grab it from <https://git-scm.com/downloads>.

#### Step 2: Download the project

```bash
git clone https://github.com/AntVena/Malwarium.git
cd Malwarium
```

Everything from here runs from inside that `Malwarium` folder.

#### Step 3: Get your microSD card ready

The device serves its in-game wiki (the "'Pedia") off the SD card, so we copy those files
onto it and format it the way the device expects. **The setup script does all of this for
you** (including wiping and reformatting the card), but first it needs to know *which*
disk your card is, so it doesn't touch the wrong one.

Put the card in your reader, plug the reader into your computer, then list your disks:

```bash
# macOS
diskutil list
```

```powershell
# Windows (PowerShell)
Get-Disk
```

Find your card in the list: **identify it by its size** (e.g. your 32GB card shows as
~32GB). Note its identifier: on macOS that's something like `disk4`; on Windows it's a
number like `2`.

> ⚠️ **Get this right: this step erases the disk you name.** Double-check the size matches
> your card and not your computer's main drive. The script refuses to touch internal or
> system disks as a safety net, but you should still confirm you've got the right one.

#### Step 4: Run the setup script

This is the one command that does everything: it formats and loads your SD card, then
erases and flashes the board with the firmware. Checking its own work at each step.

Have the **card in the reader** to start (the script will tell you when to move it into the
device). Then run, replacing `disk4` / `2` with *your* card's identifier from Step 3:

```bash
# macOS / Linux
./tools/provision.sh all --format --device disk4
```

```powershell
# Windows (PowerShell)
./tools/provision.ps1 all -Format -Device 2
```

Here's what it does, and what you'll do, along the way:

1. **Formats your SD card** and copies the 'Pedia wiki onto it. It asks you to type the
   disk identifier once to confirm the wipe: this is your last chance to back out.
2. **Pauses and asks you to move the card into the device.** Eject the card from your
   computer, pop it into the Malwarium's card slot, then connect the **device itself** to
   your computer with the USB-C cable and press Enter.
3. **Erases and flashes the board.** This takes a couple of minutes. You'll see a lot of
   progress text scroll by: that's normal.
4. **Verifies everything worked**: that the firmware landed correctly and that the device
   can read your SD card.

When it finishes you'll see lines like these, which mean success:

```
[save] empty -> seed pet=(egg) gen=1 lvl=0 tag=... blob=.../262144B (0%)
[sd] mounted 30000MB; round-trip OK
>> board provisioned + verified.
```

**And your device screen should now show a wobbling egg**, with the wiki already on the
card because you loaded it yourself.

> **Prefer to do it in two halves?** You can run the SD and board steps separately:
> `./tools/provision.sh sd --format --device disk4` (card in reader), then move the card
> into the device and run `./tools/provision.sh board`. The `all` command above just
> stitches those together with the "move the card now" prompt in between.

#### If the manual flash won't connect

**"No serial data received", or the device just won't connect.** If the device has been
sitting on its idle screen, it goes into a deep power-saving sleep that drops the USB
connection. Re-run with `--wait-wake` and **press any button on the device** when prompted:

```bash
./tools/provision.sh board --wait-wake        # macOS/Linux
./tools/provision.ps1 board -WaitWake         # Windows
```

(A truly blank, first-ever flash won't hit this: there's nothing running yet to fall
asleep.)

**The SD script says my card is "not external" and refuses to format it.** That's the
safety net working. It only formats removable cards: make sure you named your *card's*
disk identifier from Step 3, not your computer's drive.

**Windows: "running scripts is disabled on this system."** Windows blocks unsigned scripts
by default. Allow them for your session with this, then re-run the command:

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
```

**I just want to re-flash after a code change, not redo the whole card.** Use
`./tools/build_and_flash.sh` (macOS/Linux) for everyday reflashing. The full `provision`
script is for setting up a blank device the first time. It regenerates the sprite/palette
codegen and the web 'Pedia data before delegating the actual build+upload to the lighter
`./tools/flash.sh` (read `build_and_flash.sh`'s own header comment for the full pipeline
and why it's ordered that way); pass `./tools/flash.sh`'s own flags straight through, e.g.
`./tools/build_and_flash.sh --wait-wake` or `--env waveshare_s3_154_bringup`.

</details>

---

## Playing

The device has **three buttons: A, B, C.**

- **A = Next** (move the cursor / cycle) 
- **B = Accept** (choose / confirm) 
- **C = Cancel**
  (back out).
- **A and C together** is the "Exploit" chord: a hacker override used in a few special places. There's a symbol for when it's relevant.

### Hatching your egg
Your first egg is laid the moment the device boots, and it drops you straight into a
short **hatch minigame**. The first time you meet each one, a rules page comes up first
and walks you through it: **B** to read on, **C** to skip straight to the board. You
can't lose your pet here. Playing well makes the egg hatch sooner; playing badly just
means it hatches on its own clock. **A+C** brings the rules back mid-game.

Your first egg is Ransomware, and its game is **Disk Decryption**: guess a hidden key of
three colours in five tries. After each guess you're told how many colours are in the
right slot and how many are right but in the wrong slot. Crack it and the egg hatches
twice as fast.

After that the egg sits on screen with a **HATCHES IN** countdown (about 30 minutes for
a fresh egg). Near the end a flashing ⚡ appears: press **B** to crack it open and watch
it hatch, or leave it and it hatches by itself. In a hurry? Use the **Boot Accelerator**
in your bag (ITEMS) to take time off the wait.

Not every line hatches the same way. A Phishing egg plays the **Clutch Pick**, a game of
nerve where only the live egg twitches among identical decoys. A Worm egg plays the
**Isolation Protocol**, a snake-style run where every byte eaten is a minute off the
clock. A Metamorphic egg plays the **Chromatophore**: three buttons wear three colours,
and the egg has to be wearing the same colour as the water when the sweep comes past.

### Opening the menu
Press **A** (or **C**) on the main screen and the menu ring lights up. A and C walk
around it, **B** opens the focused slot, and **C** backs out. Leave it alone for a few
seconds and it tucks itself away again. A brand-new device reminds you with
**PRESS A FOR MENU** until you've done it once.

**B** on the main screen pets your pet. It answers with a heart, or tells you what is wrong. Raise
its **Bond** (STAT's second page) to +25% and it does its family's trick when you ask.

### Keeping it alive
Your creature has three needs, all shown on **STAT**. For each one, a different menu
holds the fix:

| Gauge | What it means | How to fix it |
|---|---|---|
| **FED** | How full it is. Drops slowly over the day; more is better. | Feed it: **ITEMS**, pick a food, **FEED**. You start with a few meals; more turn up while exploring (**EXPL**), in loot and in area shops. |
| **FRAG** | Fragmentation, i.e. how glitchy it is. Fights and exploring raise it; less is better. A new pet starts half-fragmented. | Run a **Defrag** (or an AV scan for a ghost, or play it as **FIREWALL**) from **MAINT**. Costs a few Bits. A QUICK defrag can fail, and the screen tells you the odds; your first pet comes with a **Defrag Tool** for a guaranteed one. Or play **FRAGGER** for it: every fragment you shoot is 1 frag off and every file you catch is 2 Bits on EASY, both doubling with each step up in difficulty (which also adds a lane). |
| **HAPPY** | Its mood. Drops slowly; more is better. | Play something in **GAMES**. Some foods help too. |

**You don't have to remember any of that.** When a need slips out of the comfortable
range, the menu slot that fixes it lights up with a **!** beside it, even while the menu
is tucked away. A blinking red **!** means it's urgent. Rather go without? **CFG → DEVICE →
CARE ALERTS** switches the marks off (and back on). Like UI MODE beside it, the choice is
remembered through restarts and updates.

The first time something comes up (a need, an error, your first walk, your first cache)
a short card explains it once. Missed one, or skipped it? **CFG → DEVICE → TIPS** lists
every card you've been shown, to read again.

Out of food? The bag says so, and the **!** for a hungry pet moves to **EXPL**, because
the walk is where food comes from. Keep a meal or two in reserve.

**Sealed caches** you find on the walk are listed in ITEMS under **CACHES**, but they open
in the **VAULT** on your side of the device (**A+C**; stop any walk first, since mid-walk
the chord opens the walk's controls). They're a good source of food and rare items.

Been away a while? The first button you press after an hour or more of quiet shows
**WHILE YOU WERE AWAY**: lockouts it went through, errors it took, fights won and lost,
caches found, and whether it hatched or evolved. Nothing happened, nothing shown.

Let **FED** hit zero and the device locks into a **SYSTEM LOCKOUT**: you get 30 seconds
to **FEED IT** (or pay Bits instead).

Starving, a lockout that runs out, or a botched defrag each count as an **error**. STAT's
**ERRORS** row shows them as pips, with the path they put your pet on beside them:
- **GOOD** (0–2 errors): it grows into a stable, helpful form.
- **BAD** (3–4): it grows into a stronger fighter that corrupts faster.
- **DYING** (5): it is failing. The home screen counts down half an hour of powered-on
  time, and only a **Yubi-Cookie** (a rare find) or a **HOTFIX** (below) can pull it back.
  Have a cookie? Press **B** on the home screen, or on the lockout's feed row, and it's
  eaten on the spot.

**Finished raising one?** A Daemon is as far as a creature grows. Once it's stored in
**ARCH**, the **SELL** row there trades it in for good, for one of three things:
- **BITS**: a fixed price for any Daemon, climbing the further past level 20 it got.
- **REIMAGE**: if the pet you're raising is the *same* Daemon, it goes back to its Script
  with no errors and keeps its level, so you get another try at the ending you wanted
  without starting a third from an egg.
- **HOTFIX**: the pet you're raising loses all its errors.

**Its time only runs while the device is on.** There's no clock inside, so switched off
your pet simply waits: it doesn't get hungry, bored or older, and it doesn't grow either.
The EVOLVE countdown on STAT counts powered-on time, so a pet carried around all day grows
up faster than one switched on for an hour each evening.

Explore the 'net (**EXPL**) for battles, loot, and Bits to spend.

### Your half of the device 
**A+C on the main screen flips to the Hacker face**: the parallel menu where *you* live
rather than the pet. It holds your operator profile and HackerTag, a **shop** of upgrades
for your rig, a **vault** where you cash things in, a **merge hub** for cooking ingredients into better
items, and the two social slots below.

You also collect **achievements** (they're yours, so they survive your pet's death),
**Titles** you can equip beside your tag, and a **Hacker Rank** that climbs as you see more
of the world.

### The Decryptogram 
A **Decryptogram** is a rare find you cash in at the vault. It puts a quote on screen with
every letter struck out (punctuation and spacing stay, so you can read the shape of the
sentence), plus a pool of the letters that are actually in it. A few of the commonest ones
start open. Pick a letter, pick a gap you think it belongs in, and if you're right *every*
instance of that letter opens at once.

**A and C move the cursor in both directions** (through the pool, then through the gaps
once you've taken a letter), and holding either runs it along. That leaves no spare button
for a cancel, so **A+C hands the letter back**. There's no way off a board once it's
started: the ticket is spent either way.

Get the whole quote out and you're paid in Bits plus a free account upgrade, and you finally
see who said it. Put one letter in the wrong place and the run is over, but that quote comes
back easier next time you find a ticket, and easier again after that, so nothing is lost
forever. Crack eight of them and a cabinet appears in **GAMES** where you can replay the ones
you've already beaten for Bits.

### The radio 
Everything wireless is off until you switch it on, and there are **two separate switches,
because listening and announcing yourself are different things to agree to**:

- **AUDIT** is how hard the device *listens*: off, passive scanning, or scanning plus
  capture. Passive only: it never transmits, deauthenticates or injects anything. Scanning
  feeds your Hacker Rank; captures land on the SD card as `.pcap` files.
- **LINK** is whether the device *transmits*: announcing your tag, your pet and your crew
  to other Malwaria nearby, which is what makes **PEERS** and 1v1 **duels** possible.
  Set it to **RESPONSIVE** and forget it: it stays silent, listens for a second or so every
  half minute, and wakes up to tell you when someone's holding a flag on your home network,
  so you can take it back. Pick that network right there on the LINK MODE page. Ten quiet minutes and it goes silent again.

A friendly duel costs nothing and pays nothing: two devices agree on a seed and each
replays the same fight locally. Nobody loses a pet. If one pet is lower level, it's raised
to match for the fight, with the extra stat points dealt at random.

**A fresh capture is a flag.** For two minutes it's *hot*, and with LINK on, any Malwarium
nearby in capture mode that can see the same network can challenge you for it: its row on
**LINK** reads **FLAG**, and B contests. Win and the flag stays yours; lose and it's theirs,
hot again for them, and you're locked out of it. Whoever holds it to the end of a full window
banks the SHAKE plus a bonus Sealed Cache. You can't refuse: get caught and the
fight starts, whatever you were doing (your screen comes back after). An egg can't fight, so
it loses any duel on the spot. Turning capture off or walking
out of range banks it early: you still get the SHAKE, but not the bonus.

**CREW** enlists you on the Red/Blue axis once you've named a home network to defend, and
grants a signature Exploit that shows up as an extra row in the A+C combat picker.

## The in-device wiki (The 'Pedia) 
You can toggle allowing your Malwarium to broadcast its own Wi-Fi network. Connect to view your glorious achievements on the big screen:

1. Turn on **CFG → RADIO → PEDIA AP**.
2. On your phone or laptop, connect to the Wi-Fi network named **`Malwarium`** (it's open:
   no password).
3. Open a browser and go to **`http://192.168.4.1/pedia`**.
> Or just follow the on-screen QR code the device will show you when you turn AP on. 

You'll get a terminal-styled wiki of every creature, item, and achievement: the ones you
haven't discovered yet show up as locked silhouettes. (There may also be a way for the
curious to peek at locked entries... but that would be telling.)

<details>
<summary><b>📖 Peek at the 'Pedia (click to expand)</b></summary>

<br>

It's a proper little site the device serves to your phone, laptop, wifi-capable TV, whatever. No internet involved. Discovered
creatures show in full colour with lore; ones you've only glimpsed in the wild are glitchy
silhouettes; the rest stay `ENCRYPTED` until you find them.

<p align="center"><img src="docs/media/pedia/landing.png" width="760" alt="'Pedia landing page"></p>
<p align="center"><img src="docs/media/pedia/creature-index.png" width="760" alt="'Pedia creature index with locked and revealed entries"></p>

</details>

---

## Updates

New builds get published to **<https://antvena.github.io/Malwarium/>**, and there are two
ways to take one. The device prefers the first; the second exists for the times it can't.

### Over Wi-Fi, from the device itself

**CFG → UPDATES → CHECK NOW.** That's the whole thing. There is no internet switch to leave
on: pressing the button *is* the permission. The device joins your network for the length of
the job, tells you what's published, asks before it installs anything, and hands the radio
back when it's done: nothing survives the job, and nothing survives a reboot.

It checks two things independently, because they version separately: the **firmware** and
the **'Pedia site** on the SD card. Either can be newer without the other. Every download is
checked against a SHA-256 the release publishes for it, and a new firmware boots on trial:
if it doesn't come up properly, the device puts the old one back by itself.

The one thing it needs first is a home network to join. Turn on **CFG → RADIO → PEDIA AP**, scan the
setup QR with your phone, and type your Wi-Fi password into the page the device serves.

### Over USB, from your browser

The same **[browser flasher](#getting-started)** that set the device up in the first place
is also the way back when Wi-Fi can't reach it. Reach for it when:

- the release notes say an update needs a cable: an over-the-air update writes into a
  spare app slot and nothing else, so it structurally **cannot** replace the bootloader or
  the partition table;
- the device won't boot at all. Holding A works even when the firmware on it is the reason
  the device is unreachable, so it still works when nothing else does;
- you'd rather not install a toolchain to update a toy.

<p align="center"><img src="docs/media/screens/flash-qr.png" width="200" alt="The flasher QR on the device"></p>

The device knows the address too: **CFG → UPDATES → FLASH OVER USB** draws it as a QR code,
derived from whatever publish host that device is pointed at, so it's right even on a fork
or a laptop.

---

## Troubleshooting

**The browser flasher can't see my device.** In order of how often it's the answer: the
cable doesn't carry data; A wasn't held down *before* the cable went in; the port picker is
filtered (the page has a **MY DEVICE ISN'T LISTED** button that shows everything); or
something else (a serial monitor, the Arduino IDE) already has the port open. Safari and
Firefox can't talk to USB at all, and no phone can.

**The device screen says the SD card won't mount.** The card must be formatted **FAT32**
(the newer "exFAT" format that big cards ship with won't work). The easiest fix is to let
the device format it: **CFG → DEVICE → FORMAT SD**, or **FORMAT THE SD CARD ONLY** on the
flasher page. Both erase the card and work at any size, including cards over 32GB that
Windows' own formatter won't do as FAT32.

**The wiki is empty, or says the card is absent.** The 'Pedia lives on the SD card, and a
browser-flashed device starts without it. Slot a card in (format it with **CFG → DEVICE →
FORMAT SD** if the device can't read it) and run **CFG → UPDATES → CHECK NOW**: the device
downloads the site itself.

**It went dark and won't come back.** Check whether it's in travel mode: that's a deliberate
deep sleep you can only leave by **holding B and C together** for a second or two. Otherwise
the ordinary idle sleep wakes on any button.

*Problems with the build-it-yourself route are in that section's own
[troubleshooting](#getting-started), inside the collapsed block.*

---

## For developers

This README is the *player* on-ramp. If you want to build, extend, or contribute to
Malwarium, the developer entry point is **[`CONTRIBUTING.md`](CONTRIBUTING.md)**: the constraints the
code is written against, where each standard lives, and how to run the gates. Start there.

---

## License

Malwarium is free software under the **GNU General Public License, version 3 or later**:
the full text is in [`LICENSE`](LICENSE).

In short: the device in your hands is yours. You may use, study, modify and redistribute
this firmware, and if you hand someone a Malwarium you must let them do the same, which
includes being able to flash their own build onto it, because a containment habitat you
can't open isn't one you own.

The QR encoder in `src/core/render/qrcodegen.c` is Project Nayuki's, used under the MIT
license; its copyright notice stays with the file. The browser flasher drives Espressif's
[esptool-js](https://github.com/espressif/esptool-js), vendored under Apache-2.0 in
[`pages/vendor/esptool-js/`](pages/vendor/esptool-js/) with its licence alongside it.

    Copyright (C) 2026 Joshua Fembock

    This program is free software: you can redistribute it and/or modify it under the
    terms of the GNU General Public License as published by the Free Software Foundation,
    either version 3 of the License, or (at your option) any later version.

    This program is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
    PARTICULAR PURPOSE. See the GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along with this
    program. If not, see <https://www.gnu.org/licenses/>.
