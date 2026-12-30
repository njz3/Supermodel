

  ####                                                      ###           ###
 ##  ##                                                      ##            ##
 ###     ##  ##  ## ###   ####   ## ###  ##  ##   ####       ##   ####     ##
  ###    ##  ##   ##  ## ##  ##   ### ## ####### ##  ##   #####  ##  ##    ##
    ###  ##  ##   ##  ## ######   ##  ## ####### ##  ##  ##  ##  ######    ##
 ##  ##  ##  ##   #####  ##       ##     ## # ## ##  ##  ##  ##  ##        ##
  ####    ### ##  ##      ####   ####    ##   ##  ####    ### ##  ####    ####
                 ####

                     A Sega Model Series Arcade Emulator.
                   Copyright 2003-2026 The Supermodel Team


                        USER MANUAL FOR SUPERMODEL


================
  Introduction
================

Supermodel emulates the Sega Model 3 arcade platform.  It uses OpenGL 2.1 and
SDL, and can run on Windows, Linux, and Mac OS X.  Development began in January
of 2011 and continues to focus on reverse engineering all aspects of the Model
3 arcade platform.

In order to use Supermodel, you must legally possess ROM images of Model 3
games.  Learning to operate Supermodel will come with a steep learning curve for
most people.  Before seeking out help, please read this user manual carefully.

Supermodel is distributed as free software under the terms of the GNU General
Public License, included in LICENSE.txt.  Additional copyright information for
software included within Supermodel is located at the bottom of this file.

Windows 64-bit builds are updated automatically and are available for download
on the official Supermodel download page.  Linux and MacOS users currently have
to compile/build their own executable from the GitHub source code repository.

The official Supermodel website:

    http://www.Supermodel3.com

Supermodel's GitHub source code repository:

    https://github.com/trzy/Supermodel


==============
  Disclaimer
==============

Supermodel is a work-in-progress, open source emulator.  Emulation in Supermodel
has evolved to the point where most games run well, however there may be some
minor visual issues.  Your experience may vary.


=====================
  Table of Contents
=====================

    --- Introduction
    --- Disclaimer
    --- Table of Contents
     1. Installing Supermodel
     2. Running Supermodel
     3. Game Compatibility
     4. Video Settings
     5. Audio Settings
     6. Controls
     7. Force Feedback
     8. Save States and NVRAM
     9. Game-Specific Comments and Tips
    10. The Configuration File
    11. Index of Command Line Options
    12. Index of Configuration File Settings
    13. Compiling the Source Code
    14. Contact Information
    15. Acknowledgments


============================
  1. Installing Supermodel
============================

To install Supermodel on Windows, extract the ZIP archive containing the
Supermodel executable to a folder of your choice.  The following files and
directories should be created:

    Name                    Description
    ----                    -----------
    Supermodel.exe          Supermodel program.  Run this.
    README.txt              This text file.
    LICENSE.txt             Supermodel license and terms of use.
    CHANGES.txt             Change log directly produces directly from the
                            source code repository.
    Assets/                 Directory containing multimedia assets required by
                            Supermodel.
    Assets/p1crosshair.bmp  Bitmap crosshair image for player 1, used when bit-
                            mapped crosshairs are enabled
                            ('--crosshair-style=bmp').
    Assets/p2crosshair.bmp  Bitmap crosshair image for player 2.
    Config/                 Directory where required configuration files are
                            stored.
    Config/Supermodel.ini   Configuration file containing default input
                            settings.
    Config/Games.xml        Game and ROM set definitions.
    Config/Overlays/        Directory for overlays of Games.xml: files that
                            add ROM patches to one game. Each file is named
                            after its ROM set (for example, srally2.xml).
    NVRAM/                  Directory where NVRAM contents will be saved.
    ROMs/                   Directory conveniently included (but not required)
                            for placing ROM sets.
    Saves/                  Directory where save states will be saved.

Supermodel requires OpenGL 2.1 and a substantial amount of both video and system
memory.  A modern 64-bit CPU and a mid range GPU are the minimum recommendations
to achieve consistent frame rates of 60 FPS.


=========================
  2. Running Supermodel
=========================

For now, Supermodel does not include a proper user interface.  It is operated
entirely from the command line.  Run 'supermodel' without any command line
arguments for an explanation of supported options.

Supermodel uses MAME-compatible ROM sets.  It loads from ZIP archives based on
file checksums and automatically detects games; therefore, file names are not
important.  Only one ZIP file can be specified on the command line. For
example:

    supermodel scud.zip -fullscreen

This will load 'scud.zip' (Scud Race) and run it in full screen mode.

A MAME merged ROM set keeps the parent and all of its clones in the parent's ZIP
file.  Supermodel then loads the game named like the ZIP file (the parent);
'-game' picks another one:

    supermodel daytona2.zip -game=dayto2pe

A clone's ZIP file name that does not exist is looked for in its parent's: with
only daytona2.zip in the folder, 'supermodel roms/dayto2pe.zip' loads dayto2pe
from daytona2.zip.  So a folder of MAME merged sets serves both MAME and
Supermodel, the clones given by their own names.  A clone can also come from a
ZIP file of its own holding only its own files, next to its parent's ZIP file,
from which the rest is read.

The drive boards' ROMs MAME's sets lack (EPR-19338A for Emergency Call
Ambulance and Le Mans 24, EPR-18261 for Le Mans 24 and Indy 500...) can be put
in the ROM folder as loose files, under the names Games.xml gives (e.g.,
epr-19338a.bin): a file missing from the ZIP files is read from there, checked
by its CRC32, so MAME's ZIP files need not be changed.

Initially, inputs are assigned according to the settings in 'Supermodel.ini',
located in the 'Config' subdirectory.

Note that there is no user interface and all messages are printed to the
command prompt.  In full screen mode, they will not be visible.


=========================
  3. Game Compatibility
=========================

Supermodel recognizes all known Model 3 ROM sets. Below is a compatibility
matrix.  Other than minor graphical issues, if any, major issues are reported
below:

   ROM Set                    Title                           Comments
+------------+-----------------------------------------+-----------------------+
| bassdx     | Sega Bass Fishing (USA)                 |                       |
|  getbassdx | Get Bass: Sega Bass Fishing (Deluxe)    |                       |
|  getbassur | Get Bass: Sega Bass Fishing (Upright)   |                       |
|  getbass   | Get Bass: Sega Bass Fishing             |                       |
+------------+-----------------------------------------+-----------------------+
| daytona2   | Daytona USA 2 Battle on the Edge        |                       |
|  dayto2pe  | Daytona USA 2 Power Edition             |                       |
+------------+-----------------------------------------+-----------------------+
| dirtdvls   | Dirt Devils (Export, Revision A)        |                       |
|  dirtdvlsu | Dirt Devils (USA, Revision A)           |                       |
|  dirtdvlsj | Dirt Devils (Japan, Revision A)         |                       |
|  dirtdvlsau| Dirt Devils (Australia, Revision A)     |                       |
|  dirtdvlsg | Dirt Devils (Export, Ver. G?)           |                       |
+------------+-----------------------------------------+-----------------------+
| eca        | Emergency Call Ambulance (Export)       |                       |
|  ecau      | Emergency Call Ambulance (USA)          |                       |
|  ecaj      | Emergency Call Ambulance (Japan)        |                       |
|  ecap      | Emergency Call Ambulance (US proto?)    |                       |
+------------+-----------------------------------------+-----------------------+
| fvipers2   | Fighting Vipers 2 (Japan, Revision A)   |                       |
|  fvipers2o | Fighting Vipers 2 (Japan)               |                       |
+------------+-----------------------------------------+-----------------------+
| harley     | Harley Davidson & L.A. Riders (Rev. B)  |                       |
|  harleya   | Harley Davidson & L.A. Riders (Rev. A)  |                       |
+------------+-----------------------------------------+-----------------------+
| lamachin   | L.A. Machineguns: Rage of the Machines  |                       |
+------------+-----------------------------------------+-----------------------+
| lemans24   | Le Mans 24 (Japan, Revision B)          |                       |
+------------+-----------------------------------------+-----------------------+
| lostwsga   | The Lost World Arcade (Japan, Rev A)    |                       |
|  lostwsgp  | The Lost World Aracde (Location Test)   |                       |
+------------+-----------------------------------------+-----------------------+
| magtruck   | Magical Truck Adventure (Japan)         |                       |
+------------+-----------------------------------------+-----------------------+
| oceanhun   | The Ocean Hunter (Japan, Revision A)    |                       |
|  oceanhuna | The Ocean Hunter (Japan)                |                       |
+------------+-----------------------------------------+-----------------------+
| scud       | Scud Race (Export, Twin/DX)             |                       |
|  scudau    | Scud Race (Australia, Twin/DX)          |                       |
|  scuddx    | Scud Race (Export, Deluxe, Revision A)  |                       |
|  scudplus  | Scud Race (Export, Twin/DX, Revision A) |                       |
|  scudplusa | Scud Race (Export, Twin/DX)             |                       |
+------------+-----------------------------------------+-----------------------+
| skichamp   | Ski Champ (Japan)                       |                       |
+------------+-----------------------------------------+-----------------------+
| spikeofe   | Spikeout Final Edition (Export)         |                       |
+------------+-----------------------------------------+-----------------------+
| spikeout   | Spikeout (Export, Revision C)           |                       |
+------------+-----------------------------------------+-----------------------+
| srally2    | Sega Rally 2 (Export)                   |                       |
|  srally2p  | Sega Rally 2 (Prototype)                | proto is non working  |
|  srally2pa | Sega Rally 2 (Prototype Version A)      | proto is non working  |
|  srally2dx | Sega Rally 2 (Export, Deluxe)           |  DX set may run slow  |
+------------+-----------------------------------------+-----------------------+
| swtrilgy   | Star Wars Trilogy (Export, Revision A)  |   see note 1 below    |
|  swtrilgya | Star Wars Trilogy (Export)              |   see note 1 below    |
|  swtrilgyp | Star Wars Trilogy (Location Test)       |   see note 2 below    |
+------------+-----------------------------------------+-----------------------+
| vf3        | Virtua Fighter 3 (Japan, Revision D)    |                       |
|  vf3c      | Virtua Fighter 3 (Japan, Revision C)    |                       |
|  vf3a      | Virtua Fighter 3 (Japan, Revision A)    |                       |
|  vf3tb     | Virtua Fighter 3 Team Battle (Japan)    |                       |
+------------+-----------------------------------------+-----------------------+
| von2       | Virtual On Oratorio Tangram (Revision B)|                       |
|  von2a     | Virtual On Oratorio Tangram (Revision A)|                       |
|  von2o     | Virtual On Oratorio Tangram             |                       |
|  von254g   | Virtual On Oratorio Tangram (Ver. 5.4g) |                       |
+------------+-----------------------------------------+-----------------------+
| vs2        | Virtua Striker 2 (Step 2.0, Export, USA)|                       |
|  vs215     | Virtua Striker 2 (Step 1.5, Export, USA)|                       |
|  vs215o    | Virtua Striker 2 (Step 1.5, Japan test?)|                       |
+------------+-----------------------------------------+-----------------------+
| vs298      | Virtua Striker 2 '98 (Step 2.0, Japan)  |                       |
|  vs29815   | Virtua Striker 2 '98 (Step 1.5, Japan)  |                       |
+------------+-----------------------------------------+------------+----------+
| vs2v991    | Virtua Striker 2 '99.1 (Step 2.1 Export, USA, Rev B) |          |
|  vs299a    | Virtua Striker 2 '99   (Step 2.1 Export, USA, Rev A) |          |
|  vs299     | Virtua Striker 2 '99   (Step 2.1 Export, USA)        |          |
|  vs299j    | Virtua Striker 2 '99.1 (Step 2.1 Japan, Rev B)       |          |
|  vs29915   | Virtua Striker 2 '99.1 (Step 1.5 Export, USA, Rev B) |          |
|  vs29915a  | Virtua Striker 2 '99   (Step 1.5 Export, USA)        |          |
|  vs29915j  | Virtua Striker 2 '99.1 (Step 1.5 Japan, Rev B)       |          |
+------------+------------------------------------------------------+----------+

Note 1: Set game to U/R in game assignment in the TEST MENU to bypass the
        "WAIT SETUP THE FEEDBACK STICK" screen
Note 2: Set game to SD in game assignment in the TEST MENU or wait a few seconds
        for the game to continue past the "WAIT SETUP THE FEEDBACK STICK" screen


=====================
  4. Video Settings
=====================

Supermodel may be run in either windowed (default) or full screen mode.  By
default, it automatically adjusts the display area to retain the aspect ratio of
the Model 3's native (and Supermodel's default) resolution, 496x384, introducing
letterboxing (black borders) as needed.

To stretch the image to fill the display, use the '-stretch' option.

Wide aspect ratios that extend the field of view horizontally are supported by
using the '-wide-screen' option.  This works well for most common aspect ratio
and additional geometry will be visible but at extremely wide aspect ratios,
objects will be culled by games, which are not aware of the extended field of
view.  Tile-based 2D background layers will not be stretched and will be
letterboxed.

On Model 2B and 2C, some games ask their geometry coprocessor whether an object
is on the 4:3 screen before drawing it.  With '-wide-screen', Supermodel finds
that test in the coprocessor's program after the game uploads it and moves its
left and right limits out to the edges of the wide image (and back when wide
screen is turned off): The House of the Dead, Rail Chase 2, Gunblade NY,
Virtual On, Fighting Vipers and Sonic the Fighters have it.  The coprocessor
programs of the other Model 2 games have no such test: objects those games
leave out can still pop in at the sides.

To stretch the 2D background layers, use '-wide-bg'.  Many games use 2D back-
grounds instead of 3D skyboxes and when playing in wide screen mode, this option
often enhances their appearance.

The '-aspect-ratio' option chooses the frame the image is shown in and how the
image fills it, with the same names as the other emulators of a cabinet front-
end: ORIGINAL (the default, the display described above), 4:3 and 16:9 (the
whole image in a frame of that shape, black bars where the shapes differ),
4:3_STRETCH and 16:9_STRETCH (the image fills the frame, distorted), 4:3_CROP
and 16:9_CROP (the image fills the frame at its proportions, what overflows is
cut).  '-crop-position' chooses the part a crop keeps and '-crop-barrel' curves
the cropped parts onto the edges, as on a cylinder seen from the front, so that
the whole image stays visible; '-barrel-center' and '-barrel-radius' shape it.
The frame fills the window with '-stretch', else it keeps its shape with black
bars around it, and '-wide-screen' fills the bars of a letterboxed frame with
the extended field of view.  For example, a 16:9 screen showing the middle of
the image at its proportions, the top and bottom curved onto the edges:

    supermodel game.zip -fullscreen -aspect-ratio=16:9_CROP -crop-barrel

During a game, the settings menu (Tab) changes these settings, applied at once,
and saves them in the settings file in use, or with 'Save for this game' in the
game's own settings file (see 'The Configuration File').  The game is paused
while the menu is open, and the wheel's force feedback stops until it closes (as
with the pause key); Escape or Tab closes it.  Its pages follow those of the
other emulators of the cabinets' front-end (linuxloader, windowsloader,
hikaruloader), in windowsloader's order: Game, Controls, Display, Sound, Force
feedback, Emulation, Outputs and network, About.  The pages scroll above the
Save buttons, which stay in view.  A setting read only when a game starts says
"Takes effect at the next start." under it.

Its 'Display' page also has the internal resolution: the size the image is drawn
at, fitted at its shape, then scaled into the frame (InternalWidth and
InternalHeight; native, the default, is the size the image has in the window).
Smaller is lighter for a small graphics card, larger smooths the edges.  It also
has the display mode (a window, full screen or a borderless window covering the
screen, each with the frame keeping its shape or stretched), the window's size
or the screen's resolution, the frame rate limit, vertical sync, the frame rate
display and HideCursor (the mouse pointer hidden over the window in any display
mode; this menu shows it while it is open).  A window can also be resized by
dragging its edges: its new size becomes the resolution.

Its 'Controls' page lists the devices found (keyboard, mouse, joysticks); 'Map'
opens a device's page, with the game's inputs, what each is bound to on that
device, its value now, and buttons to bind it to another input of the device
(press it; Escape cancels) or to unbind it.  What other devices are bound to
stays.  'Reset...' sets the device's bindings back to Supermodel's defaults.
The page also has the BackgroundInput setting.  The bindings are saved with the
other settings, as 'Input...' lines.

Its 'Force feedback' page has the ForceFeedback and SimulateDriveBoard settings
(from the next start), the device that plays the effects (ForceFeedbackDevice:
automatic, the joysticks the steering is bound to, or one of the joysticks with
force feedback, e.g., a Microsoft wheel playing them while the steering is read
from vJoy), their strength and direction (ForceFeedbackGain,
ForceFeedbackInvert), what the game asks now (constant force, spring, friction,
damper, vibration) and the limits per effect of the input system in use.  These
apply when the menu closes: the effects stop where they played and start again
as set.  Its 'Drive board' part, with Daytona USA, Sega Rally and Virtua Racing
only, has PanelSpring; its 'DIP switches' part the board's two banks of
switches, one by one, for the game alone (DriveBoardDIP1, DriveBoardDIP2, from
the next start), with what the board's program does with them.

Its 'Sound' page has the sound and music volumes (SoundVolume, MusicVolume) and
FlipStereo, applied at once, and, from the next start, the channels, the
balances and whether the sound and music boards are emulated.  Its 'Emulation'
page has, from the next start, Model 3's PowerPCFrequency, New3DEngine and
QuadRendering, Model 1's and Model 2's HighLevelGeometrizer, MultiThreaded,
GPUMultiThreaded and SimulateDriveBoard.  Its 'About' page gives the version,
the licence, the libraries used and the log file.

The menu's 'Game' page describes the game running (title, ROM set, hardware,
drive and network boards) and shows its notes from Config/GameNotes.txt: how to
change the region, special modes, cabinet setup (see 'Game-Specific Comments and
Tips').  The file is plain text, read each time the menu opens, and its format
is explained at its top; Page Up and Page Down scroll long notes.

Its 'Outputs and network' page lists what the game sends on the outputs (-outputs=net or
win): each name, its type, its meaning and the last value sent, such as the
cabinet lamps the game lights and its drive board's command bytes.  The same
list, without values, is under the Outputs settings in the Misc tab of the
configuration window (Supermodel started without arguments).  Below, the network
board's settings (Network, SimulateNet, PortIn, PortOut, AddressOut) and the
automatic link (NetAuto) and online scores (ScoreSync, ScoreServer, ScoreCabinet),
from the next start.

With '-net-auto' (NetAuto = 1; Windows), the machines that start the same game on
one local network find each other, without addresses or ports to set.  The first
one waits '-net-auto-wait' milliseconds for the others.  Machines started later
make another ring.  A machine that leaves a running ring and is started again,
with the same address, takes its place in it again.

The first machine started is number 1, except when several start within about two
seconds: they are numbered in the order of their addresses.  Machine 2 of 3 keeps
its own NVRAM (the test menu's link settings) in <game>-link2-3.nv if that file
exists, else in <game>-link2.nv.  A machine that finds no other one starts alone
with <game>.nv.  In a game whose test menu has a link setting, such as Daytona
USA, a machine set as a slave stays in its network check when it is alone, so on
every machine set <game>.nv for a single machine, <game>-link1.nv as the master
and <game>-link2.nv and the next ones as slaves.

Online scores are optional and off by default: nothing is sent then.  With
ScoreSync = 1 and the address of a score server in ScoreServer ("host:port"), or
'-score-server=host:port', the server's best scores are in the game when it
starts and the new ones are sent to it, so several machines share one table.
Supermodel sends the game's whole backup RAM (scores and settings) over plain
HTTP: use a server you trust, on your own network.  Without an answer the game
runs with its own NVRAM.  Supermodel does not include a server; its protocol is
described in Src/OSD/SDL/ScoreSync.h.  Windows only.

By default, Supermodel limits the frame rate to 60 frames per second.  This has
no impact on performance except when the frame rate exceeds 60 FPS on fast
systems.  Frame rate limiting can be disabled with the '-no-throttle' option.
Some video drivers may continue to lock to the refresh rate.

The original refresh rate is 57.524 Hz on Model 1, Model 2 and Model 3, and 60 Hz
on System 32.  The '-true-hz' option, or RefreshRate = 0 in the configuration
file, will switch to the original rate of the system.  RefreshRate can also be
set to a rate from 50 to 120 Hz.

To change the resolution, use the '-res' command line option.  For full screen
mode, use '-fullscreen'.  For example, to set a full screen 1920x1080 mode,
try:

    supermodel game.zip -res=1920,1080 -fullscreen

'-borderless-fullscreen' fills the screen with a borderless window at the
desktop's resolution instead, without a video mode change (switching to and
from other programs is then immediate); add '-stretch' to fill it, distorted.

Video settings may also be specified globally or on a per-game basis in the
configuration file, described elsewhere in this manual.

Changing video modes at run-time is not yet supported.


=====================
  5. Audio Settings
=====================

All Model 3 games have a sound board that is used for sound effects and, in
some games, background music.  A few games use additional Digital Sound Boards
(DSB) for MPEG music.  'Music' in Supermodel refers exclusively to MPEG music
produced by the DSB and 'sound' refers to both the sound effects and background
music produced by the regular sound board.

Model 3 sound and MPEG music are generated separately and then mixed by an
amplifier.  The relative signal levels are not known, so Supermodel simply
outputs all audio at full volume.  This causes the MPEG music to be too quiet
in some games ('Scud Race', 'Daytona USA 2') and too loud in others ('Star Wars
Trilogy').  The '-sound-volume' and '-music-volume' options can be used to
change the volume.  As arguments, they take a volume level in percent ranging
from 0 (muted) to 200% (maximum, doubled amplitude).  For example:

    supermodel game.zip -sound-volume=50 -music-volume=170

This command line cuts the sound volume in half and increases the music volume
by 70%.

The F9 and F10 keys can be used to adjust music volume during run-time,
while F11 and F12 control sound volume.

Clipping and distortion will occur if the combined sound and music volume
levels become too high.

To disable sound and music board emulation altogether, use the '-no-sound' and
'-no-dsb' options.  These will not merely mute the corresponding audio channels
but will prevent the audio co-processors from being emulated altogether and
may slightly improve performance, especially on single-core systems.  Save
states generated with these settings may not be able to properly restore audio
when loaded after emulation is re-enabled.

Audio settings may also be specified globally or on a per-game basis in the
configuration file, described elsewhere in this document.

Please keep in mind that MPEG music emulation is preliminary and the decoder is
buggy.  Periodic squeaks and pops occur on many music tracks.  The Sega Custom
Sound Processor (SCSP) emulator, used for sound emulation, is also still quite
buggy.  Sound glitches are known to occur now and then, and many sounds and
tunes do not sound quite correct yet.


===============
  6. Controls
===============

Game controls are fully configurable and can be mapped to keyboards, mice, and
game controllers.  Emulator functions, on the other hand, cannot be changed and
are listed below.

    Function                                Key Assignment
    --------                                --------------
    Exit                                    Escape
    Pause                                   Alt-P
    Reset                                   Alt-R
    Clear NVRAM                             Alt-N
    Crosshairs (for light gun games)        Alt-I
    Toggle 60 Hz Frame Limiting             Alt-T
    Save State                              F5
    Load State                              F7
    Change Save Slot                        F6
    Settings Menu                           Tab
    Decrease Music Volume                   F9
    Increase Music Volume                   F10
    Decrease Sound Volume                   F11
    Increase Sound Volume                   F12


Learning and Configuring Game Controls
--------------------------------------

Settings for game controls are stored in 'Supermodel.ini'.  To learn the
current configuration, use the '-print-inputs' command line option.

    supermodel -print-inputs

If you delete 'Supermodel.ini', all inputs will become unmapped and will have
to be reconfigured!

To reconfigure the inputs, use the '-config-inputs' option.  A blank window
will open up and instructions will be printed to the command prompt.  Read them
carefully!  Pressing the Escape key exits without saving changes.  Pressing 'q'
will save changes to 'Supermodel.ini'.  You can choose which input to configure
using the Up and Down arrow keys.  Clearing an input means it will be unusable.

If the configuration dialog is not responding to your key presses or mouse and
joystick movements, make sure that the blank pop-up window rather than the
command prompt is selected.  This may seem counter-intuitive but inputs are
captured by the graphical window while messages are printed to the command
prompt.


Calibrating Controls
--------------------

Some controls, in particular the accelerator and brake pedals of steering
wheels, may need calibrating before they will function properly with
Supermodel.

In order to calibrate a control, press 'b' when configuring the inputs and
follow the on-screen instructions carefully.

NOTE: After calibration, you must remap the control again or it will not
function properly!

Several input-related settings are stored in the configuration file.  Refer to
the section discussing the configuration file for more details.


XBox 360 Controllers
--------------------

For full XBox 360 controller support, the XInput system must be used on Windows
('-input-system=xinput').  Otherwise, the left and right trigger buttons cannot
be mapped individually and force feedback will not work.  Please read the
section titled 'Input Systems', further below.

Mac OS X users can use Colin Munro's XBox 360 controller driver:
http://tattiebogle.net/index.php/ProjectRoot/Xbox360Controller/OsxDriver


Analog Controls
---------------

Analog controls, such as steering wheels, pedals, and the light gun axes, can
be mapped to analog controllers, such as joysticks, wheels, and mice, if
available.  Under digital control, the analog value will increment or decrement
until it reaches its maximum/minimum values.  The rate of change can only be
set manually in the configuration file.  These options are described elsewhere
in this document.

Most analog inputs, such as the steering wheel, require two settings to be
controlled digitally.  For example, the steering wheel can be turned left and
right by setting 'Steer Left' and 'Steer Right', or it can be mapped to a
single analog control ('Full Steering').


Shifting Gears
--------------

Racing game gears can be mapped to individual buttons, including one for the
neutral position, or can be shifted sequentially.  Games which only provide two
gears name them 'Up' and 'Down'.  These should not be confused with 'Shift Up'
and 'Shift Down', the sequential shift commands.


Virtual On Twin Joysticks
-------------------------

'Virtual On Oratorio Tangram' features a twin joystick control scheme similar
to a tracked vehicle (e.g. a tank).  Movement is accomplished by pushing both
joysticks in the same direction.  Pushing and pulling in opposite directions
will turn the robot, while pulling the joysticks apart sideways or pushing them
inwards are for jumping and falling back down to the ground, respectively.

Supermodel supports mapping the individual joysticks but also provides 'macro'
controls by default.  These allow all the necessary twin joystick commands to
be replicated with individual controls.  The mapping is below:

    Macro Control       Twin Joystick Equivalent
    -------------       ------------------------
    Turn Left           Left joystick down, right joystick up.
    Turn Right          Left joystick up, right joystick down.
    Forward             Both joysticks up.
    Reverse             Both joysticks down.
    Strafe Left         Both joysticks left.
    Strafe Right        Both joysticks right.
    Jump                Left joystick left, right joystick right.
    Crouch              Left joystick right, right joystick left.


Light Guns
----------

Light gun axes can be mapped to mice, analog controls, or even digital buttons.
To simulate pointing off-screen (required in order to reload), a 'point off-
screen' input is provided which, for as long as it is pressed, will aim the gun
off-screen.  To reload, hold down this button and then, while holding it, press
the trigger.  For easier reloading, the 'InputAutoTrigger' setting can be
enabled in the configuration file (described elsewhere in this manual).

Crosshairs will be visible in full screen mode and can also be enabled in
windowed modes.  Use Alt-I to cycle through different crosshair options (enable
for a single player, both, or none).

For multiple mouse support, allowing two mice or PC light guns to be mapped,
Raw Input must be used.  This is supported only on Windows and is described
below.

For specific information on using Sinden Light guns with Supermodel, refer to
the Sinden Light gun Wiki:

https://www.sindenwiki.org/wiki/Supermodel_M3


Input Systems
-------------

Supermodel supports multiple input APIs to provide the best possible
compatibility for different input devices and configuration schemes.  On
Windows, the default is DirectInput.  On all other platforms, SDL is the only
option available.

Windows users can select between four different input systems:

    - DirectInput.  Selected with '-input-system=dinput'.  This is the default.
      It provides the best support for PC game controllers and, when emulating
      force feedback, allows all effects (if the controller supports them).
    - XInput.  Selected with '-input-system=xinput'.  This must be used with
      XBox 360 controllers, otherwise some buttons will not function properly
      and force feedback will not work.
    - Raw Input.  Selected with '-input-system=rawinput'.  This is intended for
      use with multiple mice and keyboards but is not recommended otherwise.
    - SDL.  Selected with '-input-system=sdl'.  The standard, cross-platform
      input system intended for non-Windows builds.  It is accessible on
      Windows but does not provide full support for all devices.

When switching input systems with '-input-system', you must also configure your
inputs using the same option.  For example, when running Supermodel with XInput
('supermodel game.zip -input-system=xinput'), you must also configure with
XInput ('supermodel -config-inputs -input-system=xinput').  Many settings are
not compatible between input systems.

A common mistake is to configure inputs using one system and then launch
Supermodel with another.


Troubleshooting
---------------

Common input-related problems are discussed below.


    Problem:
        No response while configuring inputs.

    Solution:
        Make sure the main window is top window, especially with the SDL input
        system.

    ---------

    Problem:
        An attached controller is not recognized at all.

    Solution:
        - On the input configuration screen, press 'I' to see information about
          the input system and check that the required controller is in the
          list.
        - If it is not in the list, check that it is plugged in and visible in
          the operating system.  If a controller is plugged in while Supermodel
          is running, Supermodel will need to be restarted in order for it to
          recognize the new controller.
        - On Windows, if after checking the above points the controller is
          still not in the list, try running Supermodel with the SDL input
          system by specifying '-input-system=sdl' on the command line.

    ---------

    Problem:
        Unable to select a particular joystick axis when configuring a mapping.

    Solution:
        This may mean that the joystick axis needs calibrating.  This can be
        done by pressing 'b' on the configuration screen and following the
        instructions.

    ---------

    Problem:
        Steering wheel pedals are not being recognized.

    Solution:
        For some steering wheels where the pedals have been configured in a
        'split axis' mode (ie. not sharing a combined axis), the values that
        the pedals send are inverted.  This means that without configuration,
        Supermodel will be unable to recognize them.  To fix this, they should
        be calibrated on the calibration screen in the same way as above.

    ---------

    Problem:
        A control isn't working despite having been calibrated.

    Solution:
        After calibration, while still in the configuration dialog, you must
        remap the control again for the new settings to take effect.

    ---------

    Problem:
        XBox 360 controller trigger buttons cannot be triggered simultaneously
        or no rumble effects.

    Solution:
        On Windows, make sure that you specify '-input-system=xinput'.


=====================
  7. Force Feedback
=====================

Force feedback is presently supported in 'Scud Race' (including 'Scud Race
Plus'), 'Daytona USA 2' (both editions), and 'Sega Rally 2' on Windows only. To
enable it, use the '-force-feedback' option.

The Model 1 and Model 2 racing games have it too, from their drive boards'
programs, emulated or simulated (the same program's logic, interrupt by
interrupt; from sm2-emu's boards and BackForceFeeder's annotated EPROM
listings): Virtua Racing and Virtua Formula (EPR-15111, in no MAME set: else
simulated), Daytona USA (EPR-16488A), Sega Rally Championship (EPR-17891), Indy
500, Sega Touring Car Championship, Over Rev and Super GT 24h (EPR-18261, the
same board as Le Mans 24's on Model 3; MAME's sets have it for stcc only).  The
Daytona USA, Sega Rally and Virtua Racing boards are set (DIP switch 4 ON) not
to measure the cabinet's centring spring at power-up, which a PC wheel does not
have: the force is there from the start.  With switch 1-4 OFF (DriveBoardDIP1),
the Daytona USA and Sega Rally boards drive the wheel one way then the other (8
to 85 seconds), and a wheel that cannot move then gets no force until the game
is reset.  Virtua Racing sends its board nothing with CABINET TYPE
STANDARD (TEST, GAME SYSTEM): a blank NVRAM in Supermodel gets the game's own
factory settings, which are not STANDARD, so nothing needs changing.

Drive board ROMs are optional: without one, the game runs without its drive
board, or with the board simulated for the Model 1 and Model 2 programs and for
Sega Rally 2's EPR-20512 (Sega Rally 2, Emergency Call Ambulance; see
'-simulate-driveboard').  They can be in the game's ZIP file or beside it in the
ROM folder (see 'Running Games').  They first appear in the MAME 0.143u6 ROM
catalog and at the time of this writing, have not yet widely proliferated.

    Game            Drive Board ROM File    Size        Checksum (CRC32)
    ----            --------------------    ----        ----------------
    Daytona USA 2   epr-20985.bin           64 KB       B139481D
    Scud Race       epr-19338a.bin          64 KB       C9FAC464
    Sega Rally 2    epr-20512.bin           64 KB       CF64350D
    Emergency Call  epr-20512.bin           64 KB       CF64350D
    Ambulance

The sizes and checksums must match those listed above.  The file names may be
different but will almost certainly contain the same identifying numbers.
Ensure that the appropriate drive board ROM files are present in the
corresponding games' ZIP archives or beside them, otherwise Supermodel will
proceed without force feedback (a line in the log says so), but for Sega Rally
2 and Emergency Call Ambulance, whose EPR-20512 is then simulated.

Of Namco's games, 'Rave Racer', 'Ace Driver', 'Ace Driver: Victory Lap', 'Dirt
Dash' and 'Motocross Go!' have force feedback, and need no other ROMs for it.
In 'Rave Racer', the steering wheel's motor must first be turned on in the test
menu: select CHECK (with the gas pedal), select FEEDBACK STEERING the same way,
and turn the wheel to change it to ON.

'Race On!' has it too, with its motor board's ROM (ro1_str-0a.ic16) in the ZIP
archive. The game then tests the board when it starts.  Save states made without
force feedback don't have it: start the game again to use it.

Force feedback will only work with the DirectInput (the default on Windows) and
XInput input systems.  XInput is intended only for XBox 360 controllers, which
do not support force feedback through DirectInput.


Tuning Force Feedback
---------------------

Force feedback can be enabled and tuned in the configuration file.  Setting
'ForceFeedback' to 1 enables it:

    ForceFeedback = 1

There are five DirectInput effects: constant force, self centering, friction,
vibration, and damper.  The strength of each can be tuned with the following
settings (constant force separately for each direction):

    DirectInputConstForceLeftMax = 100
    DirectInputConstForceRightMax = 100
    DirectInputSelfCenterMax = 100
    DirectInputFrictionMax = 100
    DirectInputDamperMax = 100
    DirectInputVibrateMax = 100

They are given as percentages and represent the maximum strength for each
effect.  A setting of 0 disables them entirely.  Values above 100% are
accepted but may clip or distort the effect.  By default, they are set to 100%,
as shown above.

XInput devices only support vibration feedback via the left and right motors.
Because the characteristics of the motors are different, the effects will feel
somewhat asymmetric.  The constant force effect is simulated with vibrations.
The relevant settings are:

    XInputConstForceThreshold = 30
    XInputConstForceMax = 100
    XInputVibrateMax = 100

The constant force threshold specifies how strong a constant force command must
be before it is sent to the controller as a vibration effect (whose strength is
determined by XInputConstForceMax).  The default values are shown above and
will require calibration by the user on a game-by-game basis to achieve the
best feel.


============================
  8. Save States and NVRAM
============================

Save states are saved and restored by pressing F5 and F7, respectively.  Up to
10 different save slots can be selected with F6.  All files are written to the
Saves/ directory, which must exist beforehand.  If you extracted the Supermodel
ZIP file correctly, it will have been created automatically.

If a Model 3 co-processor (ie. sound board, DSB, drive board) is disabled when
a save state is taken, it will not resume normal operation when the state is
loaded, even if Supermodel is running with the co-processor re-enabled.  The
drive board (and consequently, force feedback effects) is explicitly disabled
for the remainder of the session if a save state with an inactive drive board
is loaded.  Audio co-processors are not, and therefore audio playback may
eventually resume after the audio boards have booted themselves up.

Non-volatile memory (NVRAM) consists of battery-backed backup RAM and an EEPROM
chip.  The former is used for high score data and statistics whereas the latter
stores machine settings (often accessed using the Test buttons).  NVRAM is
automatically saved each time Supermodel exits and is loaded at start-up.  It
can be cleared by deleting the NVRAM files or pressing Alt-N.


=======================================
  9. Game-Specific Comments and Tips
=======================================

This section contains additional game-specific setup information, workarounds
for emulation issues, and region codes for changing the region.  The same notes,
and more, are shown during a game on the 'Game' page of the settings menu (Tab),
from Config/GameNotes.txt.


ROM Patches
-----------

A ROM patch changes a game's ROM files as they load: a hidden course, a fix, a
translation.  Each is an XML file in Assets/Patches/<ROM set>/ (for example
Assets/Patches/srally2/forest.xml), with what it does and its options.  The
'Game' page of the settings menu (Tab), or a game's 'Game Options' button in
the list of the configuration window, lists the game's patches: each is turned
on or off there, its options too (on or off, or one of their values), saved at
once in the game's section of the settings file (Patch_<patch> = true, and
Patch_<patch>_<option> = true, false or a value), from the game's next start.
A patch may need another (turned on with it) or not go with one (turned off).
A patch changes only the files the game's ROMs have (each of its files named
with its CRC32): with other versions it is not applied, and the 'Game' page
says why.

'Write the patched ROM files' on that page, or the command line option
-dump-patched-roms, writes the files the patches turned on change, patched,
into PatchedROMs/<ROM set>/: to program the EPROMs of a real board (the
Sega Rally 2 patch changes the four program EPROMs, on sockets).

A patch's format is described in Src/RomPatches.h; Scripts/RomPatches/
rompatch.py writes one from a game's files and its patched files.


Cyber Troopers Virtual-On Oratorio Tangram
------------------------------------------

To change the region, enter Test mode and press Start, Start, Service, Start,
Start, Start, Service, Service, Test.


Daytona USA 2 and Daytona USA 2 Power Edition
---------------------------------------------

By default, the 'Power Edition' ROM set features remixed music lyrics by
Takenobu Mitsuyoshi.  These can be changed back to the Dennis St. James version
in the Test Menu, under 'Game Assignments'.

The region change menu can be accessed in two different ways:

  1. Enter Test mode and push the Service and Test buttons simultaneously.
  2. Enter Test mode. Then, hold Start and press VR4, VR4, VR2, VR3, VR1, VR3,
     VR2.


Dirt Devils
-----------

To access the region change menu, enter Test mode and press Start, Start,
Service, Start, Start, Start, Service, Test.


Emergency Call Ambulance
------------------------

To play as the paramedics pushing a stretcher, highlight 'Manual' at the
transmission select screen and then perform the following sequences of gear
shifts: Shift Up, Shift Up, Shift Down, Shift Down, Shift Up.

Supermodel presently only emulates a sequential shifter but cabinets with a 4-
way H-type shifter exist and the shift sequence on this units is: 3, 3, 4, 4, 3
or 1, 1, 2, 2, 1.

Force feedback: ECA's sets have no drive board program.  Its cabinet's drive
board runs Sega Rally 2's program, epr-20512.bin (a photo of an original
dedicated cabinet's board, 838-12898, shows its EPROM labelled EPR-20512; the
manual's parts list calls it "DRIVE BD DUT", Daytona USA 2's code, which is
misleading): the game sends the wheel's torque
directly (a signed value in each byte), as Sega Rally 2 does.  Put it in
eca.zip or beside it, or keep srally2.zip in the same folder (it is found there
by its checksum).  The other drive board programs (Daytona USA 2's, Scud
Race's, Le Mans 24's, the Naomi boards') were tried on a cabinet and are not
offered: none was playable.  The game's bytes go to the board as a cabinet's
board gets them, the step of ECA's table included (1, then 5, then 9 as the
torque starts to grow, a push for the cabinet's motor to start, felt as a
small knock through the centre).  ECA's torque is mostly the front tyres'
aligning moment: with a large steering angle they grip and slide in turn, and
the torque flips every third of a second or so, knocks with the wheel held.
EcaSpring (30 % by default; Game Options, Game page, "Centring spring", saved
in ECA's section) plays a centring spring under the game's torque during the
race.


Fighting Vipers 2
-----------------

To change the region, in the 'Game Assignments' screen in Test mode, set the
cursor at the 'Country' line and press: Left, Left, Left, Right, Right, Left.
The country can then be changed using the Test switch.


Get Bass and Sega Bass Fishing
------------------------------

To change the region, enter Test mode and go to the second screen of the CRT
test ('C.R.T. Test 2/2'). Press the Service button four times and then exit the
CRT test.  Next, enter 'Game Assignments', press Service three times, then press
and hold Service and while holding, press Test.  The region select menu will
appear.


Harley-Davidson and L.A. Riders
-------------------------------

To change the region, enter Test mode and in the 'Game Assignments' screen,
press Shift Up, Shift Up, Shift Down, Shift Down, View, Music, View, Music.


L.A. Machineguns
----------------

Initial calibration in the game's service menu will be needed to make the gun
responsive. Enter the Test mode and select 'AIM SET' from the menu. When in the
calibration screen, make sure to pull the trigger first, then move your
mouse around until your max-min axis values are 255-0, then simply exit the
calibration screen and the settings should be saved.

To change the region, enter Test mode and press P1 Start, P1 Start, Service, P1
Start, P1 Start, P1 Start, Service, Test.


Le Mans 24
----------

To change the region, enter Test mode and press Start, Start, Service, Service,
Start, Test.

The game supports two cabinets, each with its own drive board, chosen by
CABINET TYPE in Test mode (GAME ASSIGNMENTS) and kept in the NVRAM:

    TWIN-LEMANS    the 'Le Mans' cabinet, with Scud Race's Model 3 drive
                   board (program EPR-19338A, a servo board) and four view
                   buttons, one per view (VR1 to VR4)
    TWIN-NORMAL    the standard cabinet, with the Model 2 drive board of
                   Indy 500 (program EPR-18261, two motor powers) and two
                   view buttons, zoom in and zoom out (VR1 and VR2; VR3 and
                   VR4 do nothing)

The drive board program Supermodel loads must match the cabinet type set in the
game: it is chosen in Config/Games.xml (the 'driveboard_program' region of
lemans24, EPR-18261 by default: comment it out and uncomment EPR-19338A to
switch), and the program's file must be in the ROM set's ZIP file.  A game set
to one cabinet with the other's drive board gets the wrong force feedback.
Using a single cabinet type, with one NVRAM file, is simpler than switching
NVRAM files between the two.  The cabinets of this fork's front-end use the
standard cabinet only (TWIN-NORMAL with EPR-18261, the default of Games.xml).


Magical Truck Adventure
-----------------------

To change the region, enter Test mode and press P1 Start, P1 Start, Service, P1
Start, Service, Test.


Namco System 22 Games (Linked Play)
-----------------------------------

'Ace Driver', 'Ace Driver: Victory Lap', 'Cyber Commando', 'Cyber Cycles', 'Rave
Racer', 'Ridge Racer 2' and 'Tokyo Wars' can be linked.  Turn on the network in
each copy of Supermodel (option '-net', or in the settings), and make a ring of
them: each one's outgoing address and port ('-address-out', '-port-out') are the
next one's address and incoming port ('-port-in').  For two copies on the same
computer:

  Supermodel raverace.zip -net -port-in=1970 -port-out=1971
  Supermodel raverace.zip -net -port-in=1971 -port-out=1970

On the same computer, each needs a folder of its own, for its settings.

Then give each machine a number of its own in the Test menu, under GAME
OPTIONS.  The bottom line of most menus says which controls to use.

  Ace Driver,     PCB ID NUMBER.  Kept when you leave Test mode.
  Victory Lap
  Cyber Commando  CPU NO. (the gun trigger changes it, the missile button leaves
                  the page).  Answer Yes! when the game asks if you want to
                  fight a challenger.
  Cyber Cycles    ID NUMBER.
  Rave Racer      CPU NUMBER (the wheel chooses, the gas pedal selects).  Kept
                  when you leave the page with EXIT.
  Ridge Racer 2   CPU NO.
  Tokyo Wars      ID NO., and the TEAM COLOR (the right trigger changes them).

Machines with the same number do not see each other.  Give each one another car,
color or team as well.


Ridge Racer (Three Monitor Version)
-----------------------------------

This cabinet has a board for each of its three screens.  Run a copy of
Supermodel for each one, linked as above, with the environment variable
SUPERMODEL_NAMCOSYSTEM22_SCREEN set to 'left' or 'right' for the sides.  Without
it, a copy is the center screen, which has the controls and can also be played
alone.

On Windows, with all three on the same computer, each from a folder of its own:

  Center:  Supermodel ridgerac3m.zip -net -port-in=1970 -port-out=1971

  Left:    set SUPERMODEL_NAMCOSYSTEM22_SCREEN=left
           Supermodel ridgerac3m.zip -net -port-in=1971 -port-out=1972

  Right:   set SUPERMODEL_NAMCOSYSTEM22_SCREEN=right
           Supermodel ridgerac3m.zip -net -port-in=1972 -port-out=1970

On three computers, each one's '-address-out' is the address of the next: the
left's for the center, the right's for the left, and the center's for the right.
They can all use the same port.  If they are 192.168.1.10 (center), 192.168.1.11
(left) and 192.168.1.12 (right):

  Center:  Supermodel ridgerac3m.zip -net -port-in=1970 -port-out=1970
             -address-out=192.168.1.11

  Left:    set SUPERMODEL_NAMCOSYSTEM22_SCREEN=left
           Supermodel ridgerac3m.zip -net -port-in=1970 -port-out=1970
             -address-out=192.168.1.12

  Right:   set SUPERMODEL_NAMCOSYSTEM22_SCREEN=right
           Supermodel ridgerac3m.zip -net -port-in=1970 -port-out=1970
             -address-out=192.168.1.10

(Each 'Supermodel' command is one line.)  Use the same version of Supermodel on
all of them, and allow it through each one's firewall.  The machines wait for
each other at every frame, so a wired network is best.  The link has no
password: do not open its port to the Internet.


Sega Rally 2
------------

As with 'Star Wars Trilogy', you may experience problems if you attempt to
start a game before any 3D graphics are displayed (for example, during the Sega
logo).

To change the region, enter Test mode and perform the following series of short
(press and release) and long (press and hold for 4-5 seconds) Service button
presses: 4 short, 2 long, 2 short, 1 long.

The ROMs hold a fifth course, FOREST, complete but in no menu.  The ROM patch
'FOREST, the hidden fifth course' (Assets/Patches/srally2/forest.xml; see ROM
Patches above) adds it to the practice's course selection, with its clock, its
rival's road and its race's end; its options: its own panel and title before
the race, rain, faint reflections on the cars, a fifth championship stage, and
the music (MOUNTAIN's by default, or another of the game's tracks, some used
by no course).  It patches the program EPROMs only, so a real board can run it
too (its MEMORY TEST still says GOOD: each part of the patch keeps the EPROMs'
CRCs).  The emulator's own patch (the ForestCourse setting) does part of this in
Supermodel only, and does nothing with the ROM patch on.


Sega Water Ski
--------------

To change the region, enter the Test mode and press Up, Up, Down, Down, Service, Test.


Ski Champ
---------

Using P1 Start to initiate a game will cause 1st person view to be selected.
The real hardware did not have a P1 Start button, it used the character select
buttons instead. Your button choice would determine the camera view for the
duration of the game.

Supermodel's default InputSkiSelect keys and their corresponding views are,

Q - 3rd person far
W - 3rd person near
E - 1st person

To start a game, during the attract mode, hold one of those keys while coining up
or simply press one if free play is set. No key held when coining up defaults
to 3rd person near.

To change the region, enter Test mode and press Select 1, Select 3, Select 1,
Select 3, Service, Service.


Spikeout
--------

To change the region, enter Test mode, place the cursor on the 'Game
Assignments' line and press Charge, Start, Jump, Start, Start, Start, Shift,
Start, Start.  The region change menu will be revealed.


Spikeout Final Edition
----------------------

To change the region, enter Test mode, place the cursor on the
'Game Assignments' line, and while holding the Service button press Jump, Start,
Jump, Start.  Then, release the Service button and press Shift, Start, Start,
Start, Charge, Start, Start, Shift, Start, Test.  The region change menu will be
revealed.


Star Wars Trilogy
-----------------

Inserting coins and starting a game before any 3D graphics have been displayed
in attract mode will result in a PowerPC crash before the stage loads.  This is
caused by an unknown emulation bug.  Simply wait until the Darth Vader sequence
appears before attempting to start a game.

If 'Star Wars Trilogy' is booting directly into the stage select screen, it is
probably because you exited Supermodel with credits still in the machine.  Clear
the NVRAM (Alt-N) and reset the game (Alt-R).

To change the region, enter Test mode and perform the following series of short
(press and release) and long (press and hold for 4-5 seconds) Service button
presses: 3 short, 2 long, 2 short, 1 long.


The Lost World
--------------

To reload, the light gun must be pointed off-screen by pressing (and holding)
the 'off-screen' button and, simultaneously, pressing the trigger to shoot.
This behavior can be changed with the 'InputAutoTrigger' setting in the
configuration file.

To change the region, enter Test mode and press P1 Start, P1 Start, Service, P1
Start, Service, Test.


The Ocean Hunter
----------------

To change the region, enter Test mode and in 'Game Assignments', press P1 Start,
P2 Start, P1 Start, P2 Start, P1 Start, P2 Start, P2 Start.


Virtua Striker 2 '98
--------------------

To change the region, enter Test mode and in 'Game Assignments', perform the
following series of short (press and release) and long (press and hold for 4-5
seconds) Service button presses: 1 long, 3 short, 1 long.


==============================
  10. The Configuration File
==============================

Supermodel reads configuration settings from 'Supermodel.ini' located in the
'Config' subdirectory.  If Supermodel was installed properly, a default file
should have been created.  When starting up, Supermodel parses settings in the
following order:

    1. Global settings are read from 'Supermodel.ini'.  These include input
       mappings and apply to all games.
    2. If the ROM set was loaded correctly, game-specific settings are read
       from 'Supermodel.ini', overriding settings from step 1.
    3. Command line options are applied, overriding settings from the previous
       steps.

In other words, command line options have the highest precedence, followed by
game-specific settings, and lastly, global settings.

A game can also have its own settings file, named after its ROM set beside
'Supermodel.ini' (e.g., 'Config/scud.ini').  When it exists, it is read instead
of 'Supermodel.ini': it is a complete file, not a layer over it, read and
written the same way.  The settings menu's 'Save for this game' button creates
it the first time as a copy of 'Supermodel.ini', then writes the menu's
settings into it, and its 'Save' button writes into the file in use.  With a
write directory, these files are in its 'Config' directory.

The '--set' option overrides a setting the way the other emulators of a cabinet
front-end do: '--set <section>.<key>=<value>' (or '--set=...'), repeatable.  The
key names a setting whatever its case and underscores ('ASPECT_RATIO' is
'AspectRatio'); the section is accepted but not used, since command line options
override every section.  'DISPLAY_MODE' (WINDOW, WINDOW_STRETCH, FULLSCREEN,
FULLSCREEN_STRETCH, BORDERLESS, BORDERLESS_STRETCH) sets 'FullScreen',
'BorderlessFullScreen' and 'Stretch'; 'WIDTH' and 'HEIGHT' (AUTO or a number of
pixels) set the internal resolution, 'InternalWidth' and 'InternalHeight';
'FFB_DEVICE' (AUTO or a joystick's name), 'FFB_STRENGTH' and 'FFB_INVERT' set
'ForceFeedbackDevice', 'ForceFeedbackGain' and 'ForceFeedbackInvert'.  A key
that is not a Supermodel setting is reported and ignored.  For example:

    supermodel scud.zip --set Display.ASPECT_RATIO=4:3_CROP --set Display.CROP_POSITION=-30

An index of all allowed settings is provided further below in this document.

NOTE: Type carefully!  Supermodel will not report syntax errors nor detect
typos.  Carefully read the discussion of the file syntax below.  To verify that
your intended settings are taking effect, check the 'error.log' file that is
produced by Supermodel during each run.


File Structure and Syntax
-------------------------

The configuration file is a list of settings grouped by sections.  All setting
names and their arguments are case sensitive.  They take the form:

    Name = Argument

Only one setting per line is allowed.  Only two types of arguments are allowed:
integers and strings.  The choice of which to use is determined by the setting.
Integers can be negative.  Strings can contain any characters and are enclosed
by double quotes.  Examples:

    IntegerSetting1 = 0
    IntegerSetting2 = 65536
    IntegerSetting3 = -32768
    StringSetting1 = "This is a string."
    StringSetting2 = "123"
    StringSetting3 = "1+1, abc, these are all valid characters!"

Many settings are simply boolean variables expecting an integer value of either
0 (disabled) or 1 (enabled).  Some settings require values and others take
strings for file names or input mappings.

Section names appear in between square brackets on their own lines.

    [ SectionName ]

Settings that appear at the beginning of the file without a preceding section
are automatically assigned to 'Global'.

Comments begin with a semicolon and extend until the end of the line.

    ; This is a comment.


Global and Game-Specific Sections
---------------------------------

Sections determine whether settings are applied globally, to all games, or to
specific games.  Game-specific settings will override global settings and can
be used to tune Supermodel on a game-by-game basis.  Global settings must be
placed in the 'Global' section and game-specific settings in sections named
after the ROM sets.  ROM sets must be typed in lower case and use the MAME
(http://www.mamedev.org) naming convention.  They can be obtained by running
'supermodel -list-games'.

Input mappings are special.  They are only read from the 'Global' section!

In the example below, custom configurations are created for 'Scud Race' and
'The Lost World'.  All other games will use the global settings.

    [ Global ]

    ; Run full screen at 1024x768
    XResolution = 1024
    YResolution = 768
    FullScreen = 1

    ; Scud Race
    [ scud ]

    ; Run at 1080p
    XResolution = 1920
    YResolution = 1080

    ; Music is too quiet by default
    SoundVolume = 50
    MusicVolume = 200

    ; The Lost World
    [ lostwsga ]

    PowerPCFrequency = 25   ; run PowerPC at 25 MHz

In this example, only 'Scud Race' will run at 1920x1080.  All other games will
use 1024x768.  'Scud Race' will also have altered volume settings.  'The Lost
World' will be run with a lower PowerPC frequency but all other games will use
the default.


Input Mappings
--------------

Input mappings are specified with strings that have their own internal syntax.
They may only be specified in the 'Global' section and are ignored elsewhere.

A mapping may be specified in one of the following three ways:

    KEY_XXX     For a key XXX on a keyboard (eg. KEY_A, KEY_SPACE, KEY_ALT).

    MOUSE_XXX   For a mouse axis (X or Y), wheel, or button (1-5) (eg.
                MOUSE_XAXIS, MOUSE_WHEEL_UP, MOUSE_BUTTON3).

    JOY1_XXX    For a joystick axis (X, Y, Z, RX, RY, RZ), POV controller
    JOY2_XXX    (1-4), or button (1-12) (e.g. JOY1_XAXIS, JOY3_POV2_UP,
    ...         JOY2_BUTTON4).

Joysticks, including game pads and steering wheels, are numbered from 1 on up.
Their ordering is system dependent and if controllers are swapped between
invocations of Supermodel, then the ordering may change.  If the number is
omitted then the mapping applies to all joysticks, eg. JOY_BUTTON1 means button
1 on any attached joystick.

In addition to the above, when using the Raw Input system on Windows (command
line option '-input-system=rawinput') it is possible to refer to a particular
mouse or keyboard by including its number in the mapping, eg. KEY2_A or
MOUSE3_XAXIS.  This allows the independent mapping of dual mice or dual light
guns (which present themselves as mice to Supermodel) for 'The Lost World'.

Mappings may be combined with a plus '+' or a comma ',' and negated with an
exclamation mark '!'.  The plus signifies that both mappings must be active to
trigger the input and the comma means that just one needs to be active.  The
exclamation mark means that a mapping must not be active.

Of the above the comma is the most useful.  It allows the mapping of several
different control methods to a single input.  For example, both a keyboard and
a joystick could be mapped to the same input.  When combining mappings in this
way, the ordering is important as mappings earlier in the list will take
precedence over later ones (see example 3 below).

When an axis is mapped to a digital input, its direction must be qualified with
a _POS or _NEG after the axis name.  For example, JOY1_XAXIS_NEG indicates that
joystick 1 must be pushed left (negative direction) in order to activate the
input.  Additionally, the following shortcuts are provided for some common
joystick axis directions:

    JOY1_LEFT  is the same as JOY1_XAXIS_NEG
    JOY1_RIGHT is the same as JOY1_XAXIS_POS
    JOY1_UP    is the same as JOY1_YAXIS_NEG
    JOY1_DOWN  is the same as JOY1_YAXIS_POS

Another axis manipulator is _INV.  This inverts an axis when it is mapped to an
analog input.  JOY1_YAXIS_INV could be used for example to invert the y-axis
of joystick 1 in Star Wars Trilogy so that it acts like a plane's yoke.

Examples:

    1. InputLeft = "KEY_LEFT,JOY1_LEFT"

        Digital input InputLeft will be triggered whenever the left arrow key
        is pressed or joystick 1 is pushed left.

    2. InputStart1 = "KEY_ALT+KEY_S"

        Both Alt and S must be pressed at the same time in order to trigger the
        digital input InputStart1 (player 1 Start button).

    3. InputSteering = "JOY1_XAXIS,MOUSE_XAXIS"

        Analog steering can be controlled with either the joystick or by moving
        the mouse.  Due to the ordering used, the joystick will take preference
        and so the mouse can only control the steering when the joystick is
        released.

The complete list of input mappings can be found in the settings index below or
by generating a configuration file using '-config-inputs'.


Controller Settings
-------------------

Several settings are available to fine tune the way Supermodel handles
controllers.


Keyboard Settings:

The rate at which analog controls' values increase or decrease when controlled
by a key can be set with the InputKeySensitivity option.  It takes a value in
the range 1-100, with 100 being the most sensitive (fastest response) and 1
being the least sensitive (slowest response).  The value is the percentage of
the full range that the control moves in each frame, and can have decimals.
The default value is 25.

The speed with which analog controls return to their rest or 'off' values after
a key has been released is configured with InputKeyDecaySpeed.  This takes a
value in the range 1-200 and is expressed as a percentage of the attack speed.
The default setting is 50, which means that analog controls take twice as long
to return to their off values as they do to reach their maximum and minimum
values.


Mouse Settings:

For a mouse it is possible to specify a rectangular area in the center of
Supermodel's display within which the mouse is considered to be inactive.  The
width and height of this zone is set with the options 'InputMouseXDeadZone' and
'InputMouseYDeadZone'.  They are expressed as a percentage 0-99 of the width
and height of the display.  The default value is 0 which disables this option.


Joystick Options:

Each joystick axis has a set of parameters that can be configured and these are
given below.  The joystick number and axis name (X, Y, Z, RX, RY, or RZ) must
be substituted in for '**' like so: InputJoy1XDeadZone.  If the joystick number
is omitted, then the option becomes the default for all joysticks, eg.
InputJoyYSaturation.

InputJoy**Deadzone: The dead zone of a joystick axis is the size of the zone
around its central or 'off' position within which the axis is considered to be
inactive.  It is important to specify this since joysticks rarely return to
their perfect center when released.  The dead zone is expressed as a percentage
0-99 of the total range of the axis and the default value is 2%.

InputJoy**Saturation: The saturation of a joystick axis is the point at which
the axis is considered to be at its most extreme position.  It can be thought
of as a measure of the sensitivity of the axis.  Like the dead zone, it is
expressed as a percentage of the axis range but its value may be larger than
100, up to a maximum of 200.  A value of 50 means that the joystick only needs
to be moved halfway in order for Supermodel to see it as fully extended.
Conversely a value of 200 means that when the joystick is at its extreme
position Supermodel will see it as only halfway.  The default sensitivity is
100%, which corresponds to a 1-to-1 mapping.  For playing driving games with a
game pad, it is sometimes a good idea to use a value larger than 100% so that
the steering feels less sensitive on a thumbstick.

InputJoy**MinVal, InputJoy**OffVal, InputJoy**MaxVal: Normally a joystick axis
will send values to Supermodel that fall within the range -32768 to +32767,
with 0 representing the central or 'off' position.  However, in some cases an
axis may behave differently.  This has been observed with certain steering
wheels that have their pedals configured in a 'split axis' mode.  The pedals
invert their range so that they send -32768 when released and +32767 when fully
depressed.  In order for Supermodel to be able to handle such cases the
minimum, off, and maximum values of the axis can be specified with these three
options.  The default values are MinVal -32768, OffVal 0, and MaxVal 32767 but
with the pedal example just given, they would need to be set to MinVal 32767,
OffVal 32767, and MaxVal -32768.

In most cases it will be unnecessary to alter the DeadZone, MinVal, OffVal, and
MaxVal options by hand as calibrating a joystick axis from within the input
configuration screens of Supermodel will set them automatically.  Only the
sensitivity option is not configured in this way.


Additional Options:

InputAutoTrigger, InputAutoTrigger2: When playing light gun games such as 'The
Lost World', the gun must be pointed off-screen and then fired in order to
reload.  With a mouse and the default mappings, this requires clicking both the
right and left mouse buttons.  In order to be able to reload the gun with just
a single click of the right mouse button, enable these options for players 1
and 2 by setting them to 1.  By default they are disabled (value 0).

Enabling these options is also recommended when playing with PC light guns as
these often map the action "point off screen and press trigger" to a single
right mouse button click.  Supermodel has been tested successfully with
UltiMarc's AimTrak light-guns.  In order to use dual PC light-guns for two
player games, the Raw Input system must be selected with the command line
option '-input-system=rawinput' and the input mappings configured for each gun.


=====================================
  11. Index of Command Line Options
=====================================

All valid command line settings are listed here, ordered by category.  Defaults
are given under the assumption that they have not been changed in the
configuration file.

Square brackets ('[' and ']') indicate optional parameters.  Angled brackets
('<' and '>') indicate mandatory parameters.  Do not type the brackets.  No
spaces may appear inside of an option.  For example, 'supermodel game.zip
-ppc-frequency=25' is correct but 'supermodel game.zip -ppc-frequency = 25' is
not.  All options are case sensitive.


    Option:         -?
                    -h

    Description:    Prints a message with an overview of the command line
                    options and how to run Supermodel.

    ----------------

    Option:         -version
                    --version

    Description:    Prints the version and quits.

    ----------------

    Option:         -list-games

    Description:    Lists all supported ROM sets.  Not all supported ROM sets
                    are playable yet.

    ----------------

    Option:         -game=<name>

    Description:    The game to load when the ZIP file holds several, as a
                    MAME merged ROM set does: the parent and its clones in the
                    parent's ZIP file.  <name> is the ROM set's name, as listed
                    by -list-games (e.g., 'supermodel daytona2.zip
                    -game=dayto2pe').  A clone whose own files are in the ZIP
                    file but not its parent's reads them from the parent's ZIP
                    file in the same directory.  Without this option, a merged
                    ROM set loads one of its clones.

    ----------------

    Option:         -write-dir=<path>
                    --write-dir=<path>

    Description:    Writes everything under this directory and nowhere else,
                    so that the rest of the disk can be read only (a cabinet
                    under Windows' Unified Write Filter, the ROM sets on a
                    network share).  The settings are read and saved in
                    <path>/Config/Supermodel.ini: the usual Supermodel.ini is
                    copied there the first time, and only read afterwards.
                    Each game's NVRAM, save states, screenshots and debug dumps
                    go to <path>/<game>/ (NVRAM/ and Saves/ in it), the game
                    being its ROM set's name (e.g., 'daytona2'), and the log to
                    <path>/Supermodel.log.  Games.xml, Music.xml, NVRAM files
                    and save states are read from there first, else from their
                    usual places.  A relative path is relative to Supermodel's
                    directory.  If it cannot be created or written, nothing
                    is saved: the settings, NVRAM files and save states are
                    read from their usual places, which are never written
                    (they are the templates), every write fails, an error is
                    printed, and a message shows over the game for 20
                    seconds.  Without it (the default), nothing changes.
                    Same as the WriteDirectory setting, which it overrides.

    ----------------

    Option:         --set <section>.<key>=<value>
                    --set=<section>.<key>=<value>

    Description:    Overrides a setting, as the other emulators of a cabinet
                    front-end do (see 'The Configuration File').  The key names
                    a setting whatever its case and underscores; the section is
                    not used.  Repeatable.

    ----------------

    Option:         -borderless-fullscreen

    Description:    Full screen in a borderless window covering the screen at
                    the desktop's resolution, without a video mode change ('-res'
                    is not used then).  With '-stretch', the image fills it.
                    Sets the FullScreen and BorderlessFullScreen settings.

    ----------------

    Option:         -aspect-ratio=<ratio>

    Description:    The frame the image is shown in and how the image fills
                    it: ORIGINAL (the default), 4:3, 16:9, 4:3_STRETCH,
                    16:9_STRETCH, 4:3_CROP, 16:9_CROP (see 'Video Settings').
                    Same as the AspectRatio setting.

    ----------------

    Option:         -crop-position=<n>
                    -crop-barrel, -no-crop-barrel
                    -barrel-center=<percent>
                    -barrel-radius=<percent>

    Description:    With 4:3_CROP and 16:9_CROP: the part kept, the cropped
                    parts curved onto the edges, the middle shown undistorted
                    and the curvature radius.  Same as the CropPosition,
                    CropBarrel, BarrelCenter and BarrelRadius settings.

    ----------------

    Option:         -output-dat=<file>

    Description:    Writes a DAT file of all supported ROM sets and quits.
                    ROM auditing tools such as ClrMamePro and RomVault use the
                    DAT file to check ROM sets and to rebuild them as merged,
                    split, or non-merged sets.  The file is in the Logiqx XML
                    format.

    ----------------

    Option:         -no-threads

    Description:    Disables multi-threading.  When enabled (the default), the
                    PowerPC, graphics rendering, and user interface are run in
                    one thread, sound emulation in a second thread, and the
                    drive board in a third.  It is enabled by default.  On
                    single-core systems, multi-threading adds overhead and
                    slows Supermodel down but can make audio sound a bit
                    smoother.

    ----------------

    Option:         -ppc-frequency=<f>

    Description:    Sets the PowerPC frequency in MHz.  By default (or if set
                    to 0) it matches the game's hardware: 66 MHz for Step 1.0,
                    100 MHz for Step 1.5 and 166 MHz for Step 2.x games.
                    Higher frequencies will allow games to do more processing
                    per frame, making them run faster in 'virtual' time, but
                    may slow down Supermodel on weaker computers.  Supermodel's
                    performance can frequently be improved by lowering the
                    PowerPC frequency (25 MHz works in many games).  In some
                    games, this will cause timing problems and jerky
                    performance.  The optimum frequency will vary from game to
                    game and system to system.  Valid values for <f> are 1 to
                    1000.

    ----------------

    Option:         -no-idle-skip

    Description:    Executes the main CPU's idle loops (loops that only wait for
                    an interrupt to change memory, or for a line of the screen)
                    in full.  By default they are detected and skipped up to the
                    next event, which saves host CPU time without changing
                    emulated timing.  Use this option if a game behaves
                    differently with idle skipping enabled.  Applies to Model 3
                    and Namco System 23 only.

    ----------------

    Option:         -fullscreen

    Description:    Runs in full screen mode.  The default is to run in a
                    window.

    ----------------

    Option:         -agent

    Description:    Lets another program drive Supermodel over its standard
                    input and output, for an autopilot or automated tests.
                    The window is hidden and never takes the focus: no full
                    screen, no keyboard, and on Windows the joysticks are read
                    in the background (see '-background-input').  The frames
                    are rendered into a frame buffer and run only on the
                    program's commands, in real time unless '-no-throttle' is
                    given.  Everything Supermodel prints goes to its
                    standard error; its standard output carries the protocol:
                    one command a line, one answer.  Once the game is loaded,
                    Supermodel writes 'ready GAME WIDTH HEIGHT', then answers.
                    A state given with '-load-state' that cannot be loaded
                    (missing, truncated, another version's) stops Supermodel
                    with exit code 1 before 'ready': the program reads the
                    end of the output instead of a game run from power-on.
                    The commands:

                      step [N]            Runs N frames (1 by default).
                                          Answer: 'ok FRAME' followed by the
                                          bytes written to the drive board
                                          meanwhile, in hex.
                      set INPUT VALUE     Holds an input: an axis (Steering,
                                          AnalogJoyX...) from -1 to 1, a
                                          pedal (Accelerator, Brake) from 0
                                          to 1, a button (Start1, Coin1...)
                                          0 or 1.  INPUT is the name of the
                                          Input... setting, without 'Input'.
                                          An axis goes the trigonometric
                                          way, as a real wheel: +1 fully
                                          left (or up), -1 fully right.
                                          A light gun's trigger is
                                          AutoTrigger (AutoTrigger2), 0 or
                                          1 (its Trigger switch is read
                                          before the inputs held).
                      setraw INPUT VALUE  The same with the raw value.
                      get INPUT           The raw value the game reads now.
                      release INPUT|all   Gives the input back to its device.
                      inputs              The game's inputs and their types.
                      obs [W H]           The last frame scaled to W x H:
                                          'obs W H', a new line, then
                                          W * H * 3 bytes, RGB, top row first.
                      shot PATH           Saves the last frame (BMP).
                      save PATH           Saves a state.
                      load PATH           Loads a state.
                      ffb                 The force feedback commands sent
                                          since the last call, device or not:
                                          'FRAME INPUT EFFECT FORCE' lines;
                                          a constant FORCE > 0 pushes to the
                                          left (towards +1), the way of the
                                          axes (a DirectInput device then
                                          receives FORCE * 10000).  A
                                          vibration with a frequency of its
                                          own ends with it, a fifth field:
                                          '23.0Hz'.
                      servo on|off        Starts or stops the drive board's
                                          journal.
                      servo               The journal: 'FRAME NMI PORT VALUE'
                                          lines, what the drive board's Z80
                                          wrote to its outputs at each NMI
                                          (2A, 2D, 2E; 29 its reply) and each
                                          new command shown to it (28).
                      outputs             The outputs (lamps, drive board).
                      ram ADDRESS LENGTH  Memory read by the main CPU (hex).
                      frame               The number of frames run.
                      tel                 The racing game's telemetry, one
                                          JSON line (see TelemetryPort), or
                                          'tel none'.
                      settle [MS]         Waits MS milliseconds before each
                                          frame, so that a device set just
                                          before a step is read in that
                                          frame with '-no-throttle'.
                      quit                Exits.

                    Force feedback still goes to the device the inputs are
                    mapped to.  'Scripts/ffbtest/smagent.py' is a Python client.

                    NVRAM works as in a normal run: when the game's .nv file
                    is missing, Supermodel starts with a blank backup RAM and
                    the game writes its own factory settings into it, saved
                    on exit.  Supermodel creates no settings of its own.  The
                    factory settings of the twin cabinet sets, such as Scud
                    Race (scud) and Daytona USA 2 (daytona2), are LINK ID
                    MASTER: without '-net' the game restarts its boot over and
                    over on 'DRIVE BOARD INITIALIZING', and with '-net' a
                    single instance waits on 'THIS IS MASTER CONTROLLER' for
                    a slave.  To test such a set alone, give it an NVRAM set
                    to LINK ID SINGLE in the test menu, run two linked
                    instances, or use a deluxe set (scuddx, dirtdvls), which
                    starts alone.

    ----------------

    Option:         -no-throttle

    Description:    Disables 60 FPS throttling.  The Model 3 runs at a 60 Hz
                    refresh rate, which Supermodel enforces if this option is
                    omitted.  Unthrottled operation may not work on some
                    systems because graphics drivers may lock the refresh rate
                    on their own.

    ----------------

    Option:         -print-gl-info

    Description:    Prints OpenGL driver information and quits.

    ----------------

    Option:         -res=<x>,<y>

    Description:    Resolution of the display in pixels, with <x> being width
                    and <y> being height.  The default is 496x384, the Model
                    3's native resolution.

    ----------------

    Option:         -crtcolors=<mode>

    Description:    Emulates other regional TV standards of the time.
                    These came with the caveat that displaying video content on
                    other regions TVs would/should have needed color corrections
                    (which was usually not done for video games, only broadcasting, etc).
                    Nowadays the world has settled on the same standards, and we
                    can transform from the old ones to the (for now) common sRGB.

                    This means one can choose between 6 different mappings now:
                    0=none (default)
                    1=ARI/D93 (recommended for all JP developed games, most likely true for all Model 3 games)
                    2=PVM_20M2U/D93
                    3=BT601_525/D93
                    4=BT601_525/D65 (recommended for all US developed games)
                    5=BT601_625/D65 (recommended for all EUR/AUS developed games)

    ----------------

    Option:         -upscalemode=<mode>

    Description:    Selects the filter for upscaling the 2D layers when
                    using a higher output resolution.

                    This means one can choose between 4 different filters now:
                    0=none (sharp pixels)
                    1=biquintic (a bit smoother)
                    2=bilinear (smooth, but lowest quality, default)
                    3=bicubic (smoothest)

    ----------------

    Option:         -show-fps

    Description:    Shows the frame rate in the window title bar.

    ----------------

    Option:         -frag-shader=<file>
                    -vert-shader=<file>

    Description:    Allows external fragment and vertex shaders to be used for
                    3D rendering.  <file> is the file path.  Files should be
                    ASCII text files containing GLSL source code.  The file
                    extension is not important.  By default, Supermodel's
                    internal shader programs are used.  These options are
                    intended for future extensibility and for use by
                    developers.

    ----------------

    Option:         -flip-stereo

    Description:    Swaps the left and right audio channels.

    ----------------

    Option:         -no-dsb

    Description:    Disables Digital Sound Board (MPEG music) emulation.  See
                    the section on audio settings for more information.

    ----------------

    Option:         -no-sound

    Description:    Disables sound board (sound effects) emulation.  See the
                    section on audio settings for more information.

    ----------------

    Option:         -music-volume=<v>
                    -sound-volume=<v>

    Description:    Specifies the volume of MPEG music produced by the Digital
                    Sound Board and the audio produced by the sound board in
                    percent.  The default is 100, which is full volume, and the
                    valid range of <v> is 0 (muted) to 200.  See the section on
                    audio settings for more information.

    ----------------

    Option:         -config-inputs

    Description:    Launches the interactive input configuration utility in the
                    command prompt window.  Allows controls to be remapped.
                    See the section on controls for more information.

    ----------------

    Option:         -force-feedback

    Description:    Enables force feedback.  Force feedback is only supported
                    in a few games (see the section on force feedback for more
                    details).  Available only on Windows.

    ----------------

    Option:         -simulate-driveboard
                    -emulate-driveboard

    Description:    Simulates the drive board, or emulates it (the default).
                    Emulated, the drive board's program runs on its Z80, as on
                    the cabinet.  Simulated, Supermodel follows the program's
                    logic instead, for the steering wheel and joystick drive
                    boards:

                        EPR-19338A  Scud Race, Dirt Devils, Le Mans 24
                                    (CABINET TYPE TWIN-LEMANS)
                        EPR-19338   Scud Race Plus
                        EPR-20985   Daytona USA 2
                        EPR-20512   Sega Rally 2, Emergency Call Ambulance
                        EPR-18261   Le Mans 24 (CABINET TYPE TWIN-NORMAL),
                                    the Model 2 drive board of Indy 500,
                                    Sega Touring Car Championship, Over Rev
                                    and Super GT 24h
                        EPR-21119   Star Wars Trilogy (joystick)
                        EPR-16488A  Daytona USA (Model 2)
                        EPR-17891   Sega Rally Championship (Model 2)
                        EPR-15111   Virtua Racing (Model 1)

                    The billboard is still emulated.  The Model 3 programs
                    read their tables from the drive board's ROM, which they
                    need, but EPR-20512: without it (ECA's sets never have
                    it), the few tables it reads with Sega Rally 2 and ECA are
                    rebuilt from what they do, and it is simulated whatever
                    this option says (C2 and C6, shakes neither game sends,
                    play nothing).  The Model 1 and Model 2 programs do not:
                    without the ROM (MAME's sets have none of them but stcc's
                    EPR-18261; Virtua Racing's EPR-15111 is in no MAME set),
                    they are simulated whatever this option says.  A
                    save state keeps the mode it was made in; a save state of
                    an emulated drive board loads in the simulated mode too.

    ----------------

    Option:         -input-system=<s>

    Description:    Sets the input system.  This is only available on Windows,
                    where the default is 'dinput' (DirectInput).  SDL is used
                    for all other platforms.  Valid choices for <s> are:

                        dinput      DirectInput.
                        xinput      XInput
                        rawinput    Raw Input.
                        sdl         SDL.

                    See the section on input systems for more details.

    ----------------

    Option:         -background-input
                    -no-background-input

    Description:    Keeps reading joysticks and wheels, and playing their force
                    feedback, while the Supermodel window is in the background
                    (for example behind a cabinet's front-end, or when another
                    window takes the focus).  By default, DirectInput reads
                    them only while the window has the focus.  The keyboard
                    and the mouse are not affected (see '-background-keyboard'
                    for the keyboard).  Applies to DirectInput only: SDL
                    always reads joysticks in the background.  Available only
                    on Windows.

    ----------------

    Option:         -background-keyboard
                    -no-background-keyboard

    Description:    Keeps reading the keyboard, the emulator's keys (Escape)
                    included, while the Supermodel window is in the background:
                    a cabinet whose front-end keeps the focus after starting
                    the game.  The keys are then read whatever window they are
                    typed in.  By default, only while the window has the focus.
                    Input systems dinput and rawinput; not sdl.  Same as the
                    BackgroundKeyboard setting.  Available only on Windows.

    ----------------

    Option:         -print-inputs

    Description:    Prints the current input configuration.

    ----------------

    Option:         -telemetry=<port>
                    -telemetry-forza=<host:port>

    Description:    Serves what a racing game knows about the cars and the race,
                    read in its memory each frame, for a motion simulator, a
                    dashboard or an autopilot: one JSON line a frame to each
                    client of this TCP port, and Forza Motorsport 7 "Data Out"
                    datagrams (the "Car Dash" format, 311 bytes) to this UDP
                    host and port, which most motion and dashboard software
                    reads.  See the TelemetryPort and TelemetryForza settings.


============================================
  12. Index of Configuration File Settings
============================================

All valid configuration file settings are listed here, ordered by category.
Please read the section describing the configuration file for more information.

All settings are case sensitive.


    Name:           MultiThreaded

    Argument:       Integer.

    Description:    If set to 1, enables multi-threading; if set to 0, runs all
                    emulation in a single thread.  Read the description of the
                    '-no-threads' command line option for more information.

    ----------------

    Name:           IdleSkip

    Argument:       Integer.

    Description:    If set to 1 (the default), the main CPU's idle loops are
                    skipped; if set to 0, they are executed in full.  Applies to
                    Model 3 and Namco System 23 only.  Equivalent to the
                    '-idle-skip' and '-no-idle-skip' command line options.

    ----------------

    Name:           ROMDirectory

    Argument:       String.

    Description:    Directory in which the settings GUI looks for ROM sets
                    (<romset>.zip) when a game is loaded from it; a clone
                    without a ZIP file of its own is loaded from its parent's
                    when that holds it, as a MAME merged ROM set does.  The
                    default is 'ROMs', relative to the working directory.  Not
                    used when a ROM set is given on the command line.

    ----------------

    Name:           WriteDirectory

    Argument:       String.

    Description:    The directory everything is written to (see the
                    '-write-dir' option, which overrides it).  Read from the
                    'Global' section of the usual Supermodel.ini only: the
                    settings themselves then move to that directory.  Empty
                    (the default), the usual places.

    ----------------

    Name:           BorderlessFullScreen

    Argument:       Boolean.

    Description:    With FullScreen, a borderless window covering the screen
                    at the desktop's resolution instead of a video mode change
                    (XResolution and YResolution are not used then).  The
                    full screen toggle keeps this choice.  Off by default.

    ----------------

    Name:           InternalWidth, InternalHeight

    Argument:       Integers, pixels; 0 for both (the default): native.

    Description:    The internal resolution: the size the image is drawn at,
                    fitted into it at its shape, then scaled into the frame
                    the AspectRatio setting places in the window.  Native: the
                    size the image has in the window, as without it.  Set in
                    the settings menu's Display page, or with --set
                    Display.WIDTH and Display.HEIGHT (AUTO for native).

    ----------------

    Name:           AspectRatio

    Argument:       String: ORIGINAL, 4:3, 16:9, 4:3_STRETCH, 16:9_STRETCH,
                    4:3_CROP or 16:9_CROP (4:3_LETTERBOX is 4:3).

    Description:    The frame the image is shown in and how the image fills
                    it (see 'Video Settings'), with the same names and meanings
                    as the other emulators of a cabinet front-end.  The frame
                    fills the window when Stretch is set, else it keeps its
                    shape in the middle of the window.  ORIGINAL (the default):
                    the usual display.

    ----------------

    Name:           CropPosition

    Argument:       Integer from -100 to 100.

    Description:    The part of the image a crop keeps: -100 the left or the
                    top, 0 the middle (the default), 100 the right or the
                    bottom.

    ----------------

    Name:           CropBarrel

    Argument:       Boolean.

    Description:    With a crop, the cropped parts compressed onto the edges
                    as on a cylinder seen from the front instead of cut, so
                    that the whole image stays visible.  Off by default.

    ----------------

    Name:           BarrelCenter

    Argument:       Integer from 0 to 100.

    Description:    With CropBarrel, the middle of the frame shown without
                    distortion, as by a plain crop, in percent of the frame.
                    The default is 60.

    ----------------

    Name:           BarrelRadius

    Argument:       Integer, in percent of the frame (10 to 300 in the menus).

    Description:    With CropBarrel, the cylinder's radius: small, a strong
                    curvature near the edges; large, an almost uniform
                    compression.  The default is 50.

    ----------------

    Name:           PowerPCFrequency

    Argument:       Integer.

    Description:    The PowerPC frequency in MHz, or 0 (the default) to match
                    the game's hardware.
                    Equivalent to the '-ppc-frequency' command line option.

    ----------------

    Name:           FullScreen

    Argument:       Integer.

    Description:    If set to 1, runs in full screen mode; if set to 0, runs in
                    a window.  Disabled by default.  Equivalent to the
                    '-fullscreen' command line option.

    ----------------

    Name:           ShowFrameRate

    Argument:       Integer.

    Description:    Shows the frame rate in the window title bar when set to 1.
                    If set to 0, the frame rate is not computed.  Disabled by
                    default.  Equivalent to the '-show-fps' command line
                    option.

    ----------------

    Name:           HideCursor

    Argument:       Boolean.

    Description:    Hides the mouse pointer while it is over the window during
                    a game, in any display mode (it is always hidden in full
                    screen).  The settings menu (Tab) shows it while it is
                    open.  On by default.  Set in the settings menu's Display
                    page, or with --set Display.HIDE_CURSOR (linuxloader's
                    name).

    ----------------

    Name:           Throttle

    Argument:       Integer.

    Description:    Controls 60 FPS throttling.  It is enabled by setting to 1
                    and disabled by setting to 0.  For more information, read
                    the description of the '-no-throttle' command line option.

    ----------------

    Name:           XResolution
                    YResolution

    Argument:       Integer.

    Description:    Resolution of the display in pixels.  The default is
                    496x384, the Model 3's native resolution.  Equivalent to
                    the '-res' command line option.

    ----------------

    Name:           FragmentShader
                    VertexShader

    Argument:       String.

    Description:    Path to the external fragment or vertex shader file to use
                    for 3D  rendering.  By default, these are not set and the
                    internal default shaders are used.  These are equivalent to
                    the '-frag-shader' and '-vert-shader' command line options.

    ----------------

    Name:           SoftwareRendering

    Argument:       Boolean value (true or false).

    Description:    If true, each frame is drawn in software instead of with
                    OpenGL.  This is slow, and is intended for debugging: the
                    software renderer is the reference for the OpenGL renderer.
                    Applies to all systems except Model 3 and PRO-1000.
                    The default is false.  There is no command line option for
                    this setting, and the GUI does not show it.

    ----------------

    Name:           EmulateDSB

    Argument:       Integer.

    Description:    Emulates the Digital Sound Board if set to 1, disables it
                    if set to 0.  See the section on audio settings for more
                    information.  A setting of 0 is equivalent to the
                    '-no-dsb' command line option.

    ----------------

    Name:           EmulateSound

    Argument:       Integer.

    Description:    Emulates the sound board and its two Sega Custom Sound
                    Processors if set to 1, disables it if set to 0.  See the
                    section on audio settings for more information.  A setting
                    of 0 is equivalent to the '-no-sound' command line option.

    ----------------

    Name:           FlipStereo

    Argument:       Integer.

    Description:    Swaps the left and right stereo channels if set to 1.  If
                    set to 0, outputs the channels normally.  Disabled by
                    default.  A setting of 1 is equivalent to using the
                    '-flip-stereo' command line option.

    ----------------

    Name:           MusicVolume
                    SoundVolume

    Argument:       Integer.

    Description:    Specifies the volume of MPEG music produced by the Digital
                    Sound Board and the audio produced by the sound board in
                    percent.  The default is 100, which is full volume, and the
                    valid range is 0 (muted) to 200%.  See the section on audio
                    settings for more information.  The equivalent command line
                    options are '-music-volume' and '-sound-volume'.

    ----------------

    Name:           MasterVolumeModel1
                    MasterVolumeModel2
                    MasterVolumeModel3
                    MasterVolumeSystem32
                    MasterVolumeNamco

    Argument:       Integer, 0 to 400 (percent; 100 by default).

    Description:    The volume of the whole mix of the Model 1, Model 2,
                    Model 3, System 32 or Namco (System 21, 22 and 23) games
                    (the platform of the game running; Model 3's for the
                    PRO-1000), after
                    SoundVolume and MusicVolume, for fine-tuning: the
                    platforms' levels are already matched in the code.  At
                    SoundVolume and MusicVolume 100 and a stereo output, the
                    games' in-game peaks are near 75-90 % of full scale on
                    every platform (measured on Daytona USA, Virtua Racing,
                    Sega Rally, Indy 500, Over Rev, Scud Race, Daytona USA 2,
                    Sega Rally 2, ECA, Le Mans 24, Dirt Devils, Rad Rally):
                    the boards that play on two channels only (Model 1's sound
                    board, Model 2's single SCSP, System 32) play them on the
                    rear ones too, which a stereo output averages with the
                    front, and get a level of their own; Model 3's front and
                    rear, averaged into a stereo output, are raised to match;
                    Sega Rally 2, Sega Rally Championship and Over Rev, well
                    below, have their own correction.  Raise SoundVolume or
                    these only by ear: past full scale the sound clips.  Set in
                    [ Global ], or for one game in its section or its own
                    file, or in the settings menu's Sound page (the running
                    game's platform), where it changes at once.

    ----------------

    Name:           ForceFeedback

    Argument:       Integer.

    Description:    If set to 1, enables force feedback emulation; if set to 0,
                    disables it (the default behavior).  Equivalent to the
                    '-force-feedback' command line option.  Available only on
                    Windows.

    ----------------

    Name:           SimulateDriveBoard

    Argument:       Integer.

    Description:    If set to 1, simulates the drive board (the drive boards
                    listed under '-simulate-driveboard', the billboard being
                    emulated); if set to 0, emulates its Z80
                    (the default behavior).  Equivalent to the
                    '-simulate-driveboard' and '-emulate-driveboard' command
                    line options.

    ----------------

    Name:           ForceFeedbackStrength

    Argument:       Integer, 1 to 8 (1 by default).

    Description:    The drive board's strength DIP switches, as an operator
                    sets them on a cabinet: 1 all OFF, as the boards leave the
                    factory (and as sm2-emu has them), 8 the most.  Each
                    board's program adds them to every force it works out
                    (Model 3's servo boards' programs: bits 2-4 of DIP 1;
                    EPR-18261: 0 to 7; Daytona USA and Virtua Racing: 0 to 28
                    of 63; Sega Rally: 0 to 7).  Read when the board starts.
                    It was 5 by default before November 2026.  The settings
                    menu no longer has it: its DIP switches (DriveBoardDIP1)
                    set the whole bank, these switches included, and replace
                    this setting for the game.

    ----------------

    Name:           PanelSpring

    Argument:       Integer, 0 to 100 (percent; 20 by default).

    Description:    The light centring spring of the Daytona USA, Sega Rally
                    and Virtua Racing panels, whose drive boards drive the
                    wheel through a clutch and make up for that spring: in
                    percent of Sega Rally's strongest torque, played as a
                    centring effect while the board is running.  The other
                    panels have none.  Set in the settings menu's Force
                    feedback page (sm2-emu's wheel_panel_spring).

    ----------------

    Name:           DriveBoardDIP1, DriveBoardDIP2

    Argument:       String of 8 characters, switches 1 to 8: '1' ON, '0'
                    OFF (empty by default).

    Description:    The drive board's two banks of DIP switches, emulated or
                    simulated, Model 1, 2 and 3 alike: a bank set replaces the
                    board's own switches, ForceFeedbackStrength included (e.g.
                    DriveBoardDIP1 = 00111100, switches 1-3 to 1-6 ON).
                    Empty, or anything but eight 0s and 1s: the board's own.
                    Switch n is bit n - 1 of the byte the program reads, a
                    switch ON reading 0; on EPR-18261's board it is bit 8 - n
                    (measured).  Read when the board starts (a line of the log
                    gives the byte).  Set for one game in the settings menu's
                    Force feedback page, which shows what the game's board
                    program does with each switch.

    ----------------

    Name:           EcaSpring

    Argument:       Integer, 0 to 100 (percent; 30 by default).

    Description:    Emergency Call Ambulance only (its drive board program,
                    Sega Rally 2's EPR-20512): a centring spring played under
                    the game's torque while the board's own spring is on (the
                    race; the board's is 9 %, and the stronger of the two
                    plays), against the knocks of the game's torque with the
                    wheel held.  0: the board's alone.  Set in the settings
                    menu's Game page for ECA, saved at once in its section
                    ([ eca ]); changed there, it applies when the menu
                    closes.

    ----------------

    Name:           FFBEnhanced

    Argument:       Boolean (false by default).  Command line: -ffb-enhanced,
                    -no-ffb-enhanced.

    Description:    Sega Rally 2 (srally2) only: the ENHANCED force feedback
                    of the native PC port (snicolast/SegaRally2Native, FFB
                    MODE ENHANCED).  During a race, the wheel's force is
                    worked out from the player's car in the game's RAM:
                    self-aligning torque from the front tyres' slip angle,
                    the surfaces (gravel and sand rougher than asphalt, snow
                    and ice lighter), bumps, the front wheels locking or
                    spinning, hits on walls and the scenery (when the game
                    plays its collision sound, or pushes the car off a wall:
                    scrapes, taps and the tail clipping a wall included) and
                    on other cars, landings,
                    a low speed centring, and the wheel's own damper.  The
                    drive board still runs; its effects are played again when
                    the race is over, and outside the races.  false: the
                    drive board's own force, as before.  Set in the settings
                    menu's Force feedback page; applied at once.

    ----------------

    Name:           FFBEnhancedPlus

    Argument:       Boolean (false by default).  Command line:
                    -ffb-enhanced-plus, -no-ffb-enhanced-plus.

    Description:    Sega Rally 2 only, with FFBEnhanced on: ENHANCED PLUS,
                    ENHANCED and its per-wheel parts, from each wheel's
                    suspension and the ground's height under it in the
                    game's RAM: the pull of a side slope (the wheel drifts
                    to the low side), the steering heavier into a dip or a
                    compression and lighter over a crest, and a bump under
                    one front wheel kicking the wheel to its side.  On a
                    landing, a front wheel down first kicks the wheel to its
                    side, and a nose-first landing thumps harder (with
                    Impacts).  Sliding on tarmac (asphalt or concrete), the
                    tyres judder, from a 5 degree slide, full from 16,
                    fading out as the car turns backwards, growing with
                    speed to full at 200 km/h, 40% lifting off,
                    full floored, as the Sega Rally 1 FFB mod's.
                    false: ENHANCED as it is.  Strengths:
                    FFBEnhancedPlusSlope, FFBEnhancedPlusLoad,
                    FFBEnhancedPlusKicks and FFBEnhancedPlusSlide, percent,
                    50 by default (the side slope, the load, the kicks under
                    one wheel, the tarmac slide's judder); "PLUS:" sliders
                    in the menu.  The
                    game simulates no drivetrain (its four wheel speeds are
                    one) and moves no weight under braking, so there is
                    nothing of either.  Applied at once.

    ----------------

    Name:           FFBEnhancedSelfAligning, FFBEnhancedRoad,
                    FFBEnhancedImpacts, FFBEnhancedDamper,
                    FFBEnhancedCentring, FFBEnhancedContactDelay

    Argument:       Integers: percent (70, 50, 70, 20 and 25 by default),
                    and frames, 0 to 15 (4 by default) for the delay.

    Description:    FFBEnhanced's strengths, as the port's wheel.ini has them
                    (ffb_sat, ffb_road, ffb_impacts, ffb_damper, ffb_spring
                    and ffb_contact_delay): the self-aligning torque (and the
                    weight of the bend), the surfaces and bumps, the hits and
                    landings, the wheel's damper effect while ENHANCED drives
                    it, the centring at low speed, and the frames a hit by
                    another car waits to fall with the picture ("Car hit
                    timing" in the menu: not a detection, car hits come
                    from the game's own collision push; counted from the old
                    collision sound, a frame after contact, so 0 is felt 1
                    frame after contact; wall hits are never delayed).  In the air, the wheel goes light: the
                    surfaces, bumps, centring and damper fade with the front
                    wheels' load, as the self-aligning torque does; the
                    landing's thump and the hits stay.
                    ForceFeedbackGain and the limits per effect apply after
                    them.  SR2_FFB_LOG=1 (environment) prints the force's
                    parts every frame of a race.

    ----------------

    Name:           FFBSrallyc

    Argument:       Boolean (false by default).  Command line:
                    -ffb-srallyc-enhanced, -no-ffb-srallyc-enhanced.

    Description:    Sega Rally Championship (srallyc, srallycb and
                    srallycdx; not srallycc and srallycdxa, whose RAM is
                    laid out differently) only: ENHANCED, effects added to
                    the drive board's own force from the game's RAM, as the
                    Sega Rally PC port's FFB extras mod has them.  A thud on landing a jump (8 frames or more
                    in the air), stronger the faster the car falls; the same
                    thud on a wall hit (the game's wall flag or crash sound),
                    away from the side hit, then a scrape while the car
                    grinds along it; a thud on a rival's contact, from the
                    game's own push on your car (its crash sound a backup),
                    away from the rival, then a rub and the shove (the wheel
                    pulled the way the rival pushes) while it leans on you;
                    stones on dirt (knocks, and a gravel buzz the wheel
                    plays itself, 30 Hz rolling, up to 48 Hz and stronger
                    sliding), a drag and squelch in mud (Lakeside's ground
                    too), a hum on grass (23 and 37 Hz), a
                    judder on tarmac only while the car slides, nothing on
                    Mountain's dirt slopes; a push and back at each gear
                    change; the board's force lightened in the air.  Only in
                    a race (not the attract mode, the menus or after game
                    over).  Worked out once a frame: the force's textures
                    are at most 30 Hz, the buzz and the hum (the wheel's
                    vibration effect, its limit per effect applying) are
                    played by the wheel at their own frequencies.  false: the
                    drive board's force alone.  Set
                    in the settings menu's Force feedback page ("Sega Rally:
                    ENHANCED"); applied at once.

    ----------------

    Name:           FFBSrallycLanding, FFBSrallycWallHit,
                    FFBSrallycWallScrape, FFBSrallycCarHit, FFBSrallycCarRub,
                    FFBSrallycCarShove, FFBSrallycGearShift,
                    FFBSrallycStones, FFBSrallycGravel, FFBSrallycMud,
                    FFBSrallycGrass, FFBSrallycJudder, FFBSrallycAir,
                    FFBSrallycGameForce

    Argument:       Integers, percent of the full force: 200, 140, 30, 160,
                    12, 40, 70, 55, 50, 35, 40, 25, 25 and 100 by default
                    (landings, hits, gear shift and the game force up to 300
                    or 200, the rest 100).

    Description:    FFBSrallyc's strengths, the PC mod's ffb_extras.ini values
                    (landing, wall_hit, car_hit, car_rub, gear_shift, the
                    surfaces' and air_weight); the wall scrape and the car
                    shove and the gravel buzz are new.  FFBSrallycAir: the
                    board's force in the air, in percent of its own.
                    FFBSrallycGameForce: the board's own force in a race, in
                    percent (more makes up for the textures over it).  The
                    mud's drag holds only against turning away from the
                    centre, not the game's centring.
                    ForceFeedbackGain and the limits per effect apply after
                    them.  SRALLYC_FFB_LOG=1 (environment) prints the parts
                    every frame of a race; SUPERMODEL_FFB_LOG=FILE (any Model
                    2 drive board) writes each frame's force, and each
                    command sent to the wheel, to FILE.

    ----------------

    Name:           FFBScud

    Argument:       Boolean (false by default).  Command line:
                    -ffb-scud-enhanced, -no-ffb-scud-enhanced.

    Description:    Scud Race (scud and scudau) only: ENHANCED, effects played
                    over the drive board's spring and rumble during a
                    race, from the player's car in the game's RAM: a pull
                    the way the car
                    slides (counter-steer), growing with the slide angle, in
                    place of the game's own slide (the board's torque is off
                    by default: FFBScudGameForce adds it back), and the
                    tyres juddering while they slide, either way (a square
                    wave in the force, as the Sega Rally 1 FFB mod's: from a
                    3 degree slide, full from 8; growing with speed from
                    100 km/h to full at 300; lifting off, at 40%; none in
                    the air); a thud on
                    car and wall hits, the way the car was knocked (a car's
                    found from the rivals' places and the car's jolt: the
                    game gives car contact no impact); a scrape while
                    touching a wall; a shove (a pull away) and a rub (a
                    rumble) from a rival
                    alongside; a push
                    at each gear change; a thump landing from a jump (the
                    car in the air found by its falling at gravity); grass (a hum), the rough gutter by
                    the walls (a rumble) and the orange run-off (a buzz)
                    under the wheels, growing with speed.  The hum, the rumble
                    and the buzz are the wheel's vibration effect, played
                    at their own frequencies.  false: the drive board's force
                    alone.  Set in the settings menu's Force feedback page
                    ("Scud Race: ENHANCED"); applied at once.

    ----------------

    Name:           FFBScudDrift, FFBScudScrub, FFBScudCarHit,
                    FFBScudWallHit, FFBScudWallScrape, FFBScudCarShove,
                    FFBScudCarRub, FFBScudGearShift, FFBScudLanding,
                    FFBScudGrass, FFBScudGutter, FFBScudRunoff,
                    FFBScudGameForce, FFBScudSpring, FFBScudGameRumble

    Argument:       Integers, percent of the full force: 100, 50, 150, 110,
                    35, 40, 30, 50, 100, 45, 50, 40, 0, 100 and 100
                    by default (the hits, the gear shift, the landings, the game force and its spring up
                    to 200, the rest 100).

    Description:    FFBScud's strengths.  FFBScudGameForce: the board's
                    torque (its slides and pushes) in a race, in percent,
                    off by default (the drift taking its place; raised to
                    mix the two);
                    FFBScudCarShove and FFBScudCarRub: a rival alongside as
                    a pull or as a rumble (0 either for the other alone);
                    FFBScudSpring: its centring spring (faded in and out
                    over a third of a second: the game cuts it as a drift
                    starts, which kicked the wheel); FFBScudGameRumble:
                    its own fixed-interval rumble (0 leaves the surfaces to
                    ENHANCED).  ForceFeedbackGain and the limits per effect
                    apply after them.  SCUD_FFB_LOG=1 (environment) prints
                    the parts every frame of a race.

    ----------------

    Name:           FFBDirt

    Argument:       Boolean (false by default).  Command line:
                    -ffb-dirt-enhanced, -no-ffb-dirt-enhanced.

    Description:    Dirt Devils (dirtdvls and its versions) only: ENHANCED,
                    the wheel's force worked out from the player's car in
                    the game's RAM during a race, the way Gaelco's ATV Track
                    drives its handlebar (one torque, no rumble, all of it
                    weighed by how hard the front wheels press on the
                    ground): a centring spring and a pull toward the
                    counter-steer in a slide, both times the front wheels'
                    load (light over a crest or with the nose up, limp in
                    the air, heavier in a compression), and stronger with
                    speed (a fifth standing, full from 45 km/h); kicks from
                    the front wheels' load against each other (a bump or a
                    rut under one front wheel pushes the wheel its way); a
                    slam and a thud (a 20 Hz vibration over a quarter of a
                    second) on landing (the ground stopping the car's fall
                    after 4 frames or more in the air), toward the front
                    wheel pressed in first, from 50 % growing with the speed
                    of the fall (full at 6 m/s) and the speed (from 18 km/h, full from 72); a
                    kick away from the
                    wall on wall hits, and away from the rival on car hits
                    (stronger with the speed they meet at).  The drive board's own torque, spring
                    and rumble are off by default (FFBDirtGameForce,
                    FFBDirtSpring, FFBDirtGameRumble), and its friction at
                    10 % (FFBDirtGameFriction).  false: the drive
                    board's force alone.  Set in the settings menu's Force
                    feedback page ("Dirt Devils: ENHANCED"); applied at
                    once.  The menu's Preset box next to it
                    sets the tuned values, the strengths' defaults
                    below; it unticks as soon as one of them changes, and
                    ticking it again restores them.  The limits per effect
                    (DirectInputFrictionMax...) are left as they are.  An
                    earlier version of the preset set the friction limits
                    to 10: if DirectInputFrictionMax or SDLFrictionMax is
                    still 10 in the configuration file, put it back to 100,
                    or the friction is 10 % of 10 % here, and 10 % with
                    ENHANCED off.

    ----------------

    Name:           FFBDirtCentring, FFBDirtSlide, FFBDirtBumps,
                    FFBDirtLanding, FFBDirtWallHit, FFBDirtCarHit,
                    FFBDirtGameForce, FFBDirtSpring, FFBDirtGameRumble,
                    FFBDirtGameFriction

    Argument:       Integers, percent of the full force: 80, 80, 80, 100,
                    100, 100, 0, 0, 0 and 10 by default (the landings, the
                    hits, the game force and its spring up to 200, the rest
                    100).

    Description:    FFBDirt's strengths.  FFBDirtCentring: the spring at
                    full lock, the front at its usual load, at speed;
                    FFBDirtSlide: the pull at a 90 degree slide is 0.6 of
                    it; FFBDirtGameForce, FFBDirtSpring and
                    FFBDirtGameRumble: the drive board's own torque, centring
                    spring and rumble, in percent of their own (all three
                    cut in the air); FFBDirtGameFriction: its friction, in
                    percent of its own (more of it hides the bumps and the
                    centring).  ForceFeedbackGain and the limits per
                    effect apply after them.  DIRT_FFB_LOG=1 (environment)
                    prints the parts every frame of a race, and what the
                    wheel is sent.

    ----------------

    Name:           ForceFeedbackDevice

    Argument:       String: a joystick's name, as the input system gives it
                    (e.g., "vJoy Device"), whatever its case; empty or AUTO
                    (the default) for automatic.

    Description:    The joystick that plays the force feedback, alone,
                    whatever device the steering is read from: on the axis
                    the steering is bound to, or its first axis with force
                    feedback.  Automatic, or that joystick not connected at
                    the start: the joysticks the steering (or the analog
                    joystick, the ski) is bound to.  Set in the settings
                    menu's Force feedback page, or with --set
                    ForceFeedback.FFB_DEVICE.

    ----------------

    Name:           ForceFeedbackGain, ForceFeedbackInvert

    Argument:       Integer, 0 to 300 (percent; 100 by default); Boolean
                    (off by default).

    Description:    The strength of all the force feedback effects, in percent
                    of what the game asks (the limits per effect, such as
                    DirectInputSelfCenterMax, apply after it), and the
                    constant force's direction inverted.  Set in the settings
                    menu's Force feedback page, or with --set
                    ForceFeedback.FFB_STRENGTH and FFB_INVERT.

    ----------------

    Name:           BackgroundInput

    Argument:       Integer.

    Description:    If set to 1, joysticks and wheels are read, and their force
                    feedback played, while the Supermodel window is in the
                    background; if set to 0, only while it has the focus (the
                    default behavior).  DirectInput only.  Equivalent to the
                    '-background-input' command line option.  Available only on
                    Windows.

    ----------------

    Name:           BackgroundKeyboard

    Argument:       Boolean (false by default).

    Description:    If true, the keyboard is read, Escape included, while the
                    Supermodel window is in the background (whatever window
                    the keys are typed in); if false, only while it has the
                    focus.  Input systems dinput and rawinput.  Set in the
                    settings menu's Controls page.  Equivalent to the
                    '-background-keyboard' command line option.  Available
                    only on Windows.

    ----------------

    Name:           DirectInputConstForceLeftMax
                    DirectInputConstForceRightMax
                    DirectInputDamperMax
                    DirectInputFrictionMax
                    DirectInputSelfCenterMax
                    DirectInputVibrateMax

    Argument:       Integer value.

    Description:    Sets strength of the five DirectInput force feedback
                    effects in percent, the constant force separately for
                    leftward and rightward forces.  Default is 100, indicating
                    full strength.  Values exceeding 100% will distort the
                    effects.  Available only on Windows.

    ----------------

    Name:           XInputConstForceMax
                    XInputVibrateMax

    Argument:       Integer value.

    Description:    Sets strength of XInput force feedback effects in percent.
                    Default is 100, indicating full strength.  Values exceeding
                    100% will distort the effects.  The constant force effect
                    is simulated using vibration.  Available only on Windows.

    ----------------

    Name:           XInputConstForceThreshold

    Argument:       Integer value.

    Description:    Minimum strength above which a Model 3 constant force
                    command will be simulated on an XInput device.
                    XInputConstForceMax determines the vibration strength for
                    this effect.  The default value is 30.  Available only on
                    Windows.

    ----------------

    Name:           Outputs

    Argument:       String.

    Description:    Manages MAME Hooker compatible outputs.
                    Valid options are:
                      - none    - default, disables outputs.
                      - win     - Use Windows messages (only on Windows).
                      - net     - Use network messages.

                    See OutputsWithLF, OutputsTCPPort and
                    OutputsUDPBroadcastPort settings when using 'net' option.
                    Can only be set in the 'Global' section.

                    What is sent: the cabinet lamps (LampStart, LampView1-4,
                    LampLeader, and RawLamps, the lamp port's byte; Model 1's
                    games write theirs to the I/O board, Virtua Racing's VR1-4
                    buttons light LampView1-4), the drive board's commands
                    (RawDrive), and for some Model 1 and Model 2 games what
                    they keep in RAM, read once a frame:
                      - Credits       the credits the game shows (most
                                      racing games start at the first credit
                                      and send none).
                      - P1_Ammo, P2_Ammo   the bullets left in the gun
                                      (Virtua Cop, Virtua Cop 2, The House
                                      of the Dead).
                      - P1_Life, P2_Life   the lives left, or Rail Chase 2's
                                      life bar (208 when full).
                      - P1_CtmRecoil, P2_CtmRecoil   1 while the gun fires:
                                      3 frames at each shot (the ammo
                                      dropping), or the gun's motor the game
                                      drives (Gunblade NY, Behind Enemy
                                      Lines).
                      - P1_Damaged, P2_Damaged   1 for 10 frames when the
                                      player is hit (the life dropping).
                    The in-game menu's 'Outputs and network' page lists what
                    the running game sends, with each meaning.

    ----------------

    Name:           OutputsWithLF

    Argument:       Boolean value (true or false).

    Description:    When using 'net' option for 'Outputs', this setting determines whether
                    messages are terminated with a line feed character.  The
                    default is false. Can only be set in 'Global' section.

    ----------------

    Name:           OutputsTCPPort

    Argument:       Integer value.

    Description:    When using 'net' option for 'Outputs', this setting determines the
                    TCP port to use for network messages. Can only be set in 'Global'
                    section.  If the port is already in use (by another
                    Supermodel, for instance), a message says so and the game
                    runs without network outputs once OK is clicked.

    ----------------

    Name:           OutputsUDPBroadcastPort

    Argument:       Integer value.

    Description:    When using 'net' option for 'Outputs', this setting determines the
                    UDP broadcast port to use for network messages. Can only be set
                    in 'Global' section.

    ----------------

    Name:           DriveBoardNetReply

    Argument:       Boolean value (true or false).

    Description:    When using 'net' option for 'Outputs', the drive board's
                    command bytes also go out as 'm3ffb = XX' (hexadecimal, next
                    to RawDrive), and a client driving a real drive board with
                    them (BackForceFeeder in its raw mode) may send back the
                    byte the board replied, 'm3ffb_rx = XX' (hexadecimal). On
                    Model 2 these are 'm2ffb' and 'm2ffb_rx'. With
                    this setting true, the default, the game reads that reply
                    in place of the emulated board's from the first one
                    received until that client disconnects; the emulated board
                    goes on running, its force feedback included. False ignores
                    the replies. Can only be set in 'Global' section.

    ----------------

    Name:           TelemetryPort

    Argument:       Integer value, 0 to 65535.

    Description:    The racing games' telemetry: a TCP port on which each
                    client gets one JSON line a frame.  0, the default, serves
                    none.  The keys, in metres, seconds, radians, m/s and
                    m/s^2, with y up and a value the game does not give null:
                    frame, game, state (attract, select, race, pause, over,
                    replay or unknown: a motion platform should park unless it
                    is race, and after 200 ms without a line), racing,
                    time_left, lap_time, last_lap, best_lap, race_time, stage,
                    player and others (the other cars), each car with x, y, z,
                    heading, pitch, roll, rotation, speed, vx, vy, vz, ax, ay,
                    az, along, alat, avert (in the car's frame: speeding up,
                    towards its right, up), yaw_rate, pitch_rate, roll_rate,
                    impact, gear (-1 reverse, 0 neutral), rpm, rpm_max,
                    rpm_idle, lap, progress, position, gaps and controls.  A
                    client's lines, each answered with one JSON line:
                      fields all | fields KEY,KEY...  The keys sent, dotted
                                                      paths ('player.speed',
                                                      'others.x').
                      others N | others all           The nearest other cars.
                      every N                         One frame in N.
                      udp forza HOST:PORT | udp off   The Forza datagrams.
                      list                            The keys the game fills.
                    The games decoded so far: Daytona USA 2 (daytona2) and
                    Sega Rally 2 (srally2).  The same protocol as sm2-emu's,
                    the Model 2 emulator.  Can only be set in the 'Global'
                    section; '-telemetry=<port>' on the command line.

    ----------------

    Name:           TelemetryForza

    Argument:       String, HOST:PORT.

    Description:    Sends the racing games' telemetry as Forza Motorsport 7
                    "Data Out" datagrams ("Car Dash", 311 bytes) to this UDP
                    host and port, for motion and dashboard software.  Empty,
                    the default, sends none.  Can only be set in the 'Global'
                    section; '-telemetry-forza=<host:port>' on the command
                    line.

    ----------------

    Name:           ForestCourse

    Argument:       Boolean value (true or false). Default is false.

    Description:    Sega Rally 2 (srally2) only, in its section, '[ srally2 ]':
                    adds FOREST, a complete course of the game's that no menu
                    shows, as a fifth panel of the practice's course
                    selection.  Turned on or off on the 'Game' page of the
                    settings menu (Tab), or in the window of the game's 'Game
                    Options' button in the configuration window's list, which
                    save it in that section at once; it takes effect at the
                    next course selection (the game's own program is given
                    back when turned off).  The panel's photo is built in; a
                    256x128 BMP file, Config/srally2_forest.bmp, replaces it
                    if there.  The practice's rival drives FOREST's own line
                    (the ROMs held a copy of MOUNTAIN's route there).  FOREST's
                    weather (SNOWY's falling particles, which its textures
                    have no snowflake for) falls as rain, and the car's
                    reflections (a texture FOREST makes much more opaque) are
                    made as faint as on the other courses.  The race's end
                    (the staff roll after CLEARED, the ranking) has FOREST's
                    own shots (the game hung there).  The title shown at the
                    race's start and the music remain MOUNTAIN's.
                    Linked cabinets choosing FOREST all need it on.

    ----------------

    Names:          InputStart1
                    InputStart2
                    InputCoin1
                    InputCoin2
                    InputServiceA
                    InputServiceB
                    InputTestA
                    InputTestB

    Argument:       String.

    Description:    Mappings for common inputs: player 1 and 2 Start buttons,
                    both coin slots, and both Service and Test buttons.  Can
                    only be set in the 'Global' section.

    ----------------

    Names:          InputJoyDown
                    InputJoyDown2
                    InputJoyLeft
                    InputJoyLeft2
                    InputJoyRight
                    InputJoyRight2
                    InputJoyUp
                    InputJoyUp2

    Argument:       String.

    Description:    Mappings for 4-way digital joysticks (players 1 and 2).
                    These controls appear in 'Virtua Fighter 3', 'Fighting
                    Vipers 2', 'Spikeout', etc.  Can only be set in the
                    'Global' section.

    ----------------

    Names:          InputEscape
                    InputEscape2
                    InputGuard
                    InputGuard2
                    InputKick
                    InputKick2
                    InputPunch
                    InputPunch2

    Argument:       String.

    Description:    Mappings for fighting game buttons (players 1 and 2).  Can
                    only be set in the 'Global' section.

    ----------------

    Names:          InputBeat
                    InputCharge
                    InputJump
                    InputShift

    Argument:       String.

    Description:    Mappings for 'Spikeout' and 'Spikeout Final Edition'
                    buttons.  Can only be set in the 'Global' section.

    ----------------

    Names:          InputDesertTankMachineGun
                    InputDesertTankCannon

    Argument:       String.

    Description:    Mappings for the 'Desert Tank' gun buttons.  Can only be
                    set in the 'Global' section.

    ----------------

    Name:           InputGunPedal

    Argument:       String.

    Description:    Mapping for the light gun's foot pedal ('Time Crisis').
                    Hold it to leave cover; release it to hide and reload.
                    Can only be set in the 'Global' section.

    ----------------

    Name:           InputLongPass
                    InputLongPass2
                    InputShortPass
                    InputShortPass2
                    InputShoot
                    InputShoot2

    Argument:       String.

    Description:    Mappings for the 'Virtua Striker 2' series of games
                    (players 1 and 2).  Can only be set in the 'Global'
                    section.

    ----------------

    Name:           InputSteering

    Argument:       String.

    Description:    Mapping for the analog steering wheel axis, used in all
                    driving games.  Can only be set in the 'Global' section.

    ----------------

    Name:           InputSteeringLeft
                    InputSteeringRight

    Argument:       String.

    Description:    Mappings for digital control of the steering wheel,
                    intended for users who do not have an analog controller.
                    Can only be set in the 'Global' section.

    ----------------

    Name:           InputBrake
                    InputAccelerator

    Argument:       String.

    Description:    Mappings for brake and accelerator pedals used in driving
                    games.  These are analog axes but can also be mapped to
                    digital inputs if needed.  Can only be set in the 'Global'
                    section.

    ----------------

    Name:           InputGearShift1
                    InputGearShift2
                    InputGearShift3
                    InputGearShift4
                    InputGearShiftN

    Argument:       String.

    Description:    Mappings for the gear box used in driving games.  In games
                    with only two gears (e.g. 'Le Mans 24'), InputGearShift1
                    maps to 'Up' and InputGearShift2 to 'Down'.  A neutral
                    position can also be selected.  Can only be set in the
                    'Global' section.

    ----------------

    Name:           InputGearShiftDown
                    InputGearShiftUp

    Argument:       String.

    Description:    Mappings for sequential shifting.  These allow gears to be
                    selected sequentially: N, 1, 2, 3, 4.  Can only be set in
                    the 'Global' section.

    ----------------

    Name:           InputVR1
                    InputVR2
                    InputVR3
                    InputVR4

    Argument:       String.

    Description:    Mappings for the 'VR' (color-coded view select) buttons in
                    racing games (e.g. 'Scud Race', 'Daytona USA 2', etc.)  Can
                    only be set in the 'Global' section.

    ----------------

    Name:           InputViewChange

    Argument:       String.

    Description:    Mapping for the view change button used in 'Sega Rally 2',
                    'Dirt Devils', and 'Emergency Car Ambulance'.  Can only be
                    set in the 'Global' section.

    ----------------

    Name:           InputHandBrake

    Argument:       String.

    Description:    Mapping for the hand brake button used in 'Sega Rally 2'.
                    Can only be set in the 'Global' section.

    ----------------

    Name:           InputTwinJoyCrouch
                    InputTwinJoyForward
                    InputTwinJoyJump
                    InputTwinJoyReverse
                    InputTwinJoyStrafeLeft
                    InputTwinJoyStrafeRight
                    InputTwinJoyTurnLeft
                    InputTwinJoyTurnRight

    Argument:       String.

    Description:    Mappings for 'macro' commands for 'Virtual On Oratorio
                    Tangram'.  These allow movements to be mapped to single
                    digital inputs and do not require the use of two joysticks.
                    Can only be set in the 'Global' section.

    ----------------

    Name:           InputTwinJoyDown1
                    InputTwinJoyDown2
                    InputTwinJoyLeft1
                    InputTwinJoyLeft2
                    InputTwinJoyRight1
                    InputTwinJoyRight2
                    InputTwinJoyUp1
                    InputTwinJoyUp2

    Argument:       String.

    Description:    Mappings for the individual joysticks used by 'Virtual On
                    Oratorio Tangram'.  The left stick is stick #1 and the
                    right stick is #2.  Can only be set in the 'Global'
                    section.

    ----------------

    Name:           InputTwinJoyShot1
                    InputTwinJoyShot2
                    InputTwinJoyTurbo1
                    InputTwinJoyTurbo2

    Argument:       String.

    Description:    Mappings for the shot (trigger) and turbo buttons located
                    on the left (1) and right (2) joysticks in 'Virtual On
                    Oratorio Tangram'.  Can only be set in the 'Global'
                    section.

    ----------------

    Name:           InputAnalogJoyDown
                    InputAnalogJoyLeft
                    InputAnalogJoyRight
                    InputAnalogJoyUp

    Argument:       String.

    Description:    Mappings for digital control of the analog joystick used in
                    'Star Wars Trilogy'.  Two inputs are provided for the two
                    directions available on each axis.  Can only be set in the
                    'Global' section.

    ----------------

    Name:           InputAnalogJoyX
                    InputAnalogJoyY

    Argument:       String.

    Description:    Mappings for X and Y axes of the analog joystick in 'Star
                    Wars Trilogy'.  Can only be set in the 'Global' section.

    ----------------

    Name:           InputAnalogJoyTrigger
                    InputAnalogJoyEvent

    Argument:       String.

    Description:    Mappings for the trigger and Event button in 'Star Wars
                    Trilogy'.  Can only be set in the 'Global' section.

    ----------------

    Name:           InputThrottle
                    InputThrottleUp
                    InputThrottleDown

    Argument:       String.

    Description:    Mappings for the throttle lever in the Model 1 flight games
                    'Wing War' and 'Star Wars Arcade'.  InputThrottle is an
                    analog axis; the up and down buttons move the lever and
                    leave it where it is (the axis takes over when moved).
                    The lever starts at its minimum.  Can only be set in the
                    'Global' section.

    ----------------

    Name:           InputHeightLever
                    InputHeightLeverUp
                    InputHeightLeverDown

    Argument:       String.

    Description:    Mappings for the height lever in 'Air Rescue', which
                    also raises and lowers the gun barrel in 'Desert Tank'.
                    It works like the throttle lever, but starts at the
                    centre, and InputHeightLever is a full analog axis.  Can
                    only be set in the 'Global' section.

    ----------------

    Name:           InputFlightView1
                    InputFlightView2
                    InputFlightView3
                    InputFlightView4

    Argument:       String.

    Description:    Mappings for the four view buttons in 'Wing War'.  Can
                    only be set in the 'Global' section.

    ----------------

    Name:           InputAnalogJoy2Down
                    InputAnalogJoy2Left
                    InputAnalogJoy2Right
                    InputAnalogJoy2Up
                    InputAnalogJoy2X
                    InputAnalogJoy2Y
                    InputAnalogJoy2Trigger
                    InputAnalogJoy2Trigger2

    Argument:       String.

    Description:    Mappings for the second (gunner's) analog joystick and its
                    two buttons in 'Star Wars Arcade'.  Can only be set in the
                    'Global' section.

    ----------------

    Name:           InputGunDown
                    InputGunDown2
                    InputGunLeft
                    InputGunLeft2
                    InputGunRight
                    InputGunRight2
                    InputGunUp
                    InputGunUp2

    Argument:       String.

    Description:    Mappings for digital control of the light guns in 'The Lost
                    World'.  Inputs for motion in each direction are provided.
                    Can only be set in the 'Global' section.

    ----------------

    Name:           InputGunX
                    InputGunX2
                    InputGunY
                    InputGunY2

    Argument:       String.

    Description:    Mappings for both analog axes of the light guns in 'The
                    Lost World'.  Can only be set in the 'Global' section.

    ----------------

    Name:           InputOffscreen
                    InputOffscreen2
                    InputTrigger
                    InputTrigger2

    Argument:       String.

    Description:    Mappings for the light gun triggers and off-screen
                    controls in 'The Lost World'.  The off-screen button aims
                    the light gun off-screen while it is pressed, which makes
                    re-loading possible.  Can only be set in the 'Global'
                    section.

    ----------------

    Name:           InputAutoTrigger
                    InputAutoTrigger2

    Argument:       Integer.

    Description:    When set to 1, the off-screen button will also
                    automatically reload (no need to pull the trigger).  Can
                    only be set in the 'Global' section.

    ----------------

    Name:           InputKeySensitivity

    Argument:       Number.

    Description:    The rate at which analog control values increase/decrease
                    when controlled by a key, as a percentage of the full range
                    per frame.  Valid range is 1-100, with 1 being the least
                    sensitive (slowest response).  The default is 25.  Can only
                    be set in the 'Global' section.

    ----------------

    Name:           InputKeyDecaySpeed

    Argument:       Number.

    Description:    The rate at which analog control values return to their
                    rest or 'off' position after a key has been released.  The
                    value is expressed as a percentage of the attack speed,
                    ranging from 1-200.  The default is 50, meaning analog
                    controls take twice as long to return to their rest state
                    as they do to reach their minimum/maximum values.  Can only
                    be set in the 'Global' section.

    ----------------

    Name:           InputLeverSpeed

    Argument:       Number.

    Description:    The rate at which a lever (the throttle in 'Wing War' and
                    'Star Wars Arcade', and the height lever in 'Air Rescue'
                    and 'Desert Tank') moves while its up or down button is
                    held, as a percentage of its full range per frame.  Valid
                    range is 0.1-100.  The default is 2, which moves the lever
                    through its full range in about a second.  Can only be set
                    in the 'Global' section.

    ----------------

    Name:           InputMouseXDeadZone
                    InputMouseYDeadZone

    Argument:       Integer.

    Description:    Specifies a rectangular region in the center of the display
                    within which the mouse is considered inactive.  Expressed
                    as percentages, from 0-99, of the width and height of the
                    display.  The default values are 0, which disable this
                    option.  Can only be set in the 'Global' section.

    ----------------

    Name:           InputJoy**DeadZone

    Argument:       Integer.

    Description:    '**' must be the joystick number and axis (eg. '1X', '2RZ',
                    etc.).  If the joystick number is omitted, the setting will
                    apply to all joysticks.  Specifies the dead zone as a
                    percentage, 0-99, of the total range of the axis.  Within
                    the dead zone, the joystick is inactive.  This is useful
                    for joysticks that are 'noisy' when at rest.  Can only be
                    set in the 'Global' section.

    ----------------

    Name:           InputJoy**Saturation

    Argument:       Integer.

    Description:    '**' must be the joystick number and axis (eg. '1X', '2RZ',
                    etc.).  If the joystick number is omitted, the setting will
                    apply to all joysticks.  Specifies the saturation, the
                    position at which the joystick is interpreted as being in
                    its most extreme position, as a percentage of the total
                    range of the axis, from 0-200.  Values exceeding 100% mean
                    the axis will not use its full range.  A value of 200 means
                    that the range will be halved (fully pressed will only
                    register as 50%).  The default is 100, a 1-to-1 mapping.
                    Can only be set in the 'Global' section.

    ----------------

    Name:           InputJoy**MinVal
                    InputJoy**MaxVal
                    InputJoy**OffVal

    Argument:       Integer.

    Description:    '**' must be the joystick number and axis (eg. '1X', '2RZ',
                    etc.).  If the joystick number is omitted, the setting will
                    apply to all joysticks.  Specifies the maximum, minimum, or
                    offset value of an axis.  The range is -32768 to 32768.  By
                    default, MinVal is -32768, OffVal is 0, and MaxVal is
                    32767.  Can only be set in the 'Global' section.


=================================
  13. Compiling the Source Code
=================================

First, ensure that OpenGL, SDL (http://www.libsdl.org), and zlib
(http://zlib.net) are installed. GLEW (http://glew.sourceforge.net) is
included in the source tree and does not need to be installed separately.

Next, extract the Supermodel source code and copy the appropriate Makefile
from the Makefiles/ directory to the base directory (that is, the one above
Src/ and Makefiles/).  Makefiles for 32-bit Windows (Microsoft Visual C++
2008), Linux/UNIX (GCC), and Mac OS X (GCC) are provided, all requiring GNU
Make.  For Windows developers, MinGW (http://www.mingw.org) provides GNU Make.
Alternatively, you can write a Makefile compatible with Microsoft Nmake and
submit it for inclusion in the next release. ;)  Consult the Visual Studio
documentation to learn how to configure the Microsoft compiler for command line
operation.

Edit SDL_LIBPATH and SDL_INCLUDEPATH to reflect the location of the SDL
development library and header files.  This should only be necessary for
Windows.  The UNIX and Mac OS X Makefiles should be able to automatically
locate SDL if it was installed properly.

On Windows, Supermodel is compiled with the multi-threaded, static version of
the run-time library (/MT option).  However, the SDL and zlib development
libraries, and the SDL run-time DLL, are distributed for use with the dynamic
run-time (/MD option).  They must all be recompiled using /MT to work with
Supermodel.  Alternatively, Supermodel's Makefile can be edited to use the /MD
option.

When everything is ready, rename the appropriate Makefile to 'Makefile' and run
'make'.  If all goes well it should produce a Supermodel binary.


===========================
  14. Contact Information
===========================

The official Supermodel web site is:

    http://www.Supermodel3.com

Questions?  Comments?  Contributions?  Your feedback is welcome!  A discussion
forum is available at the web site and the primary author, Bart Trzynadlowski,
can be reached by email at:

    supermodel.emu@gmail.com

We ask that you remain mindful of the following courtesies:

    - Do NOT ask about ROMs.
    - Do NOT request features.
    - Do NOT ask about release dates of future versions.


=======================
  15. Acknowledgments
=======================

Numerous people contributed their precious time and energy to this project.
Without them, Supermodel would not have been possible.  In no particular order,
we would like to thank:

    - Ville Linde, original Supermodel team member and MAMEDev extraordinaire
    - Stefano Teso, original Supermodel team member
    - ElSemi, for all sorts of technical information and insight
    - R. Belmont, for DSB code and modified Amp library from his music player,
      M1, and the Mac OS X port
    - Naibo Zhang, for his work on Model 3 graphics
    - krom, for adding in the remaining ROM sets
    - Andrew Lewis (a.k.a. Andy Geezer), for dumping the drive board ROMs and
      providing region codes
    - The Guru, for his efforts in dumping Model 3 ROM sets
    - Brian Troha & The Dumping Union, for their continuing efforts in adding
      new Model 3 ROM sets
    - Abelardo Vidal Martos, for providing extremely useful video recordings of
      actual Model 3 games
    - Andrew Gardner, for fruitful discussion
    - Chad Reker, Alex Corrigan, pcvideogamer, and Groni, for being especially
      thorough play-testers
    - Charles MacDonald, for his helpful description of the System 24 tile
      generator
    - Andreas Naive, Olivier Galibert, David Haywood & MAME for the interface
      to and decryption code for the Sega 315-5881 protection device

Supermodel includes code from the following projects:

    - zlib:                     http://zlib.net
    - minizip:                  http://www.winimage.com/zLibDll/minizip.html
    - YAZE-AG:                  http://www.mathematik.uni-ulm.de/users/ag/yaze/
    - Amp by Tomislav Uzalec
    - The OpenGL Extension Wrangler Library (GLEW):
                                http://glew.sourceforge.net
    - MAME:                     https://www.mamedev.org

The OpenGL Extension Wrangler Library
Copyright (C) 2002-2008, Milan Ikits <milan ikits[]ieee org>
Copyright (C) 2002-2008, Marcelo E. Magallon <mmagallo[]debian org>
Copyright (C) 2002, Lev Povalahev
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

* Redistributions of source code must retain the above copyright notice,
  this list of conditions and the following disclaimer.
* Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.
* The name of the author may be used to endorse or promote products
  derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
THE POSSIBILITY OF SUCH DAMAGE.

Parts of Supermodel, mainly its Sega Model 1 and Model 2 and Namco System 21,
22 and 23 support, are based on code from MAME.  The files concerned say so in
the comment at the top of each file.  Supermodel as a whole, including those
files, is distributed under the GNU General Public License (see LICENSE.txt).
The authors of that code made it available under the following license:

Copyright (c) Aaron Giles
Copyright (c) Alex W. Jackson
Copyright (c) Andreas Naive
Copyright (c) Angelo Salese
Copyright (c) Ariane Fugmann
Copyright (c) Bryan McPhail
Copyright (c) David Haywood
Copyright (c) ElSemi
Copyright (c) Ernesto Corvi
Copyright (c) Fabio Priuli
Copyright (c) Farfetch'd
Copyright (c) hap
Copyright (c) K.Wilkins
Copyright (c) Karl Stenerud
Copyright (c) Matthew Daniels
Copyright (c) Miguel Angel Horna
Copyright (c) Morten Shearman Kirkegaard
Copyright (c) Naibo
Copyright (c) Nathan Woods
Copyright (c) Olivier Galibert
Copyright (c) Peter Wilhelmsen
Copyright (c) Phil Stroffolino
Copyright (c) Philip Bennett
Copyright (c) R. Belmont
Copyright (c) Robbbert
Copyright (c) Ryan Holtz
Copyright (c) Samuel Neves
Copyright (c) smf
Copyright (c) superctr
Copyright (c) Tony La Porta
Copyright (c) Vas Crabb
Copyright (c) Ville Linde
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
