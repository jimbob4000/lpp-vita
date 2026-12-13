# RetroFlow extensions to Lua Player Plus Vita

This fork adds Lua functions and a few behaviour changes to
[Lua Player Plus Vita](https://github.com/Rinnegatamante/lpp-vita) for
[RetroFlow Launcher](https://github.com/jimbob4000/RetroFlow-Launcher). Everything else works as
described in the [official documentation](https://rinnegatamante.github.io/lpp-vita/), and the
functions below follow the same layout.

- [Checking for a feature](#checking-for-a-feature)
- [Extended module](#extended-module)
- [System](#system)
- [Sound](#sound)
- [Database](#database)
- [CopyIcons module](#copyicons-module)
- [Changes to existing behaviour](#changes-to-existing-behaviour)
- [Faster cover loading](#faster-cover-loading)
- [Credits](#credits)

## Checking for a feature

A script can check whether the eboot it runs on has a function before using it, and fall back
to the standard functions if not. RetroFlow does this for the sound effect player:

```lua
if Sound.openEffect then
    -- this eboot has the effect player
end
```

---

## Extended module

The `Extended` table is created before `index.lua` runs. Functions that check their argument
count raise a Lua error on a wrong count, unless the eboot is built with `-DSKIP_ERROR_HANDLING`.
RetroFlow calls the ones that read game files through `pcall`.

### Extended.extractSfoPSPX()

```
table Extended.extractSfoPSPX(string filename)
```

Read the `PARAM.SFO` of a PSP or PS1 game without extracting any files.

**Usage example:**
```lua
local ok, sfo = pcall(Extended.extractSfoPSPX, "ux0:pspemu/ISO/game.iso")
if ok and sfo then
    print(sfo.TITLE, sfo.DISC_ID)
end
```

**Parameters**

| Parameter | Description |
|---|---|
| filename | A `.iso`, a compressed ISO (CSO, ZSO or DAX, detected from the file header) or an `EBOOT.PBP` (detected by the `.pbp` extension). |

**Returns** A table with the keys `TITLE`, `CATEGORY`, `DISC_ID`, `DISC_VERSION`, `REGION` and
`PSP_SYSTEM_VER`, or `nil` if the file isn't supported or has no SFO. A key is only present if
the SFO has a value for it.

*Used in RetroFlow* to name and identify PSP and PS1 games during a scan.

### Extended.pspGetPic1()

```
bool Extended.pspGetPic1(string filename, string dest)
```

Extract `PIC1.PNG` (the background image) from a PSP game.

**Usage example:**
```lua
if Extended.pspGetPic1(game_path, "ux0:data/MyApp/pic1.png") then
    bg = Graphics.loadImage("ux0:data/MyApp/pic1.png")
end
```

**Parameters**

| Parameter | Description |
|---|---|
| filename | A `.iso` or a compressed ISO (CSO, ZSO or DAX). `EBOOT.PBP` isn't supported. |
| dest | Where to write the PNG. Missing parent folders are created. |

**Returns** `true` if the file was written, otherwise `false`.

*Used in RetroFlow* for PSP game backgrounds.

### Extended.crc32()

```
int Extended.crc32(string data, int previous_crc, bool as_hex)
```

Calculate the standard CRC-32 (the polynomial used by zlib and PNG) of a string.

**Usage example:**
```lua
local crc = 0
local f = io.open(path, "rb")
while true do
    local chunk = f:read(16384)
    if not chunk then break end
    crc = Extended.crc32(chunk, crc)
end
f:close()
local hex = string.format("%08x", crc % 0x100000000)
```

**Parameters**

| Parameter | Description |
|---|---|
| data | The string to checksum. |
| previous_crc | The result of an earlier call, to checksum data in pieces **(optional)**. |
| as_hex | `true` returns an 8-character lowercase hex string instead of a number **(optional)**. |

**Returns** The CRC as an integer, or as a hex string if `as_hex` is `true`.

Lua integers are 32-bit and signed on the Vita, so the integer can be negative. Use
`crc % 0x100000000` before formatting it, as in the example.

*Used in RetroFlow* to identify ROMs, including files inside `.zip` archives.

### Extended.crc32File()

```
string Extended.crc32File(string filename)
```

Calculate the CRC-32 of a whole file. The file is read in 4 KB pieces in C.

**Usage example:**
```lua
local crc = Extended.crc32File("ux0:app/PSPEMUCFW/sce_module/adrenaline_user.suprx")
```

**Parameters**

| Parameter | Description |
|---|---|
| filename | The file to checksum. |

**Returns** An 8-character lowercase hex string, or `nil, "Error opening file"`.

*Used in RetroFlow* to check which Adrenaline modules are installed.

### Extended.archiveGetContents()

```
table Extended.archiveGetContents(string filename)
```

List the entries of a `.zip` file.

**Usage example:**
```lua
local names = Extended.archiveGetContents("ux0:data/RetroFlow/ROMS/game.zip")
if names and #names == 1 then
    print("single file: " .. names[1])
end
```

**Parameters**

| Parameter | Description |
|---|---|
| filename | A file ending in `.zip` (any case). Other archive types aren't supported. |

**Returns** An array of entry names, including folders, in the order they're stored. `nil` for
other extensions or a zip that can't be opened.

*Used in RetroFlow* to look inside zipped ROMs.

### Extended.getPNGDimensions()

```
int, int Extended.getPNGDimensions(string filename)
```

Read a PNG's width and height from its header, without loading the image. Only the first 24
bytes are read, in a single read.

**Usage example:**
```lua
local w, h = Extended.getPNGDimensions("ux0:data/cover.png")
if w then
    print(w .. " x " .. h)
end
```

**Parameters**

| Parameter | Description |
|---|---|
| filename | The PNG file. |

**Returns** `width, height`, or `nil, message` if the file can't be opened or isn't a PNG.

*Used in RetroFlow* to size covers of mixed shapes in the flat view.

### Extended.executeUriNPXS()

```
void Extended.executeUriNPXS(string uri)
```

Open a URI with `sceAppMgrLaunchAppByUri` (flag `0x40000`), the way system apps are opened.

**Usage example:**
```lua
Extended.executeUriNPXS("psgm:play?titleid=PCSE00023")
```

**Parameters**

| Parameter | Description |
|---|---|
| uri | The URI to open. |

*Used in RetroFlow* to launch Vita games.

### Extended.loadFontIntoMemory()

```
int Extended.loadFontIntoMemory(string filename)
```

Read a font file into memory once, so several fonts can be made from it with
`Extended.loadFontFromMemory`.

**Usage example:**
```lua
font_buffer = Extended.loadFontIntoMemory("app0:/DATA/font.woff")
```

**Parameters**

| Parameter | Description |
|---|---|
| filename | The font file. |

**Returns** A font buffer handle. Raises an error if the file can't be read.

The buffer is never freed, because fonts made from it keep using it. Load each font file once and
reuse the buffer.

*Used in RetroFlow* in `index.lua` and `addons/recovery.lua`.

### Extended.loadFontFromMemory()

```
int Extended.loadFontFromMemory(int font_buffer)
```

Create a font from a buffer made by `Extended.loadFontIntoMemory`. It works like a font from
`Font.load`, with all the `Font` functions.

**Usage example:**
```lua
local buffer = Extended.loadFontIntoMemory("app0:/DATA/font.woff")
fnt20 = Extended.loadFontFromMemory(buffer)
fnt25 = Extended.loadFontFromMemory(buffer)
Font.setPixelSizes(fnt20, 20)
Font.setPixelSizes(fnt25, 25)
```

**Parameters**

| Parameter | Description |
|---|---|
| font_buffer | A buffer from `Extended.loadFontIntoMemory`. |

**Returns** A font handle, with a starting size of 16. Raises an error if the buffer isn't a font
buffer or the font can't be loaded.

*Used in RetroFlow* to make all of its font sizes from one file.

### Extended.copyIconToAppmeta()

```
bool Extended.copyIconToAppmeta(string app_path)
```

Copy an installed app's `sce_sys/icon0.png` to `ur0:appmeta/<TITLEID>/icon0.png`, where the
system keeps app icons. This uses [copyicons](https://github.com/jimbob4000/copyicons), a fork
of cy33hc's [copyicons](https://github.com/cy33hc/copyicons) built as a library for this repo
(`libs/libcopyicons.a`).

**Usage example:**
```lua
if not System.doesFileExist("ur0:/appmeta/" .. titleid .. "/icon0.png") then
    if Extended.copyIconToAppmeta("ux0:/app/" .. titleid) then
        icon_path = "ur0:/appmeta/" .. titleid .. "/icon0.png"
    end
end
```

**Parameters**

| Parameter | Description |
|---|---|
| app_path | The app's folder, for example `"ux0:/app/PCSE00023"`. The last part must be the title ID (at most 9 characters). |

**Returns** `true` if the image was copied or is already in `ur0:appmeta`, otherwise `false` (for
example, if the app has no `icon0.png`).

Before copying, the library tries to mount the app's `sce_pfs` through `shellUserMountById`.
That function comes from VitaShell's kernel module, so this repo links a stub
(`source/include/extended/copyicons_compat.c`) that always fails, and the copy goes ahead without
the mount.

*Used in RetroFlow* when an app has no icon in `ur0:appmeta`.

### Extended.copyPicToAppmeta()

```
bool Extended.copyPicToAppmeta(string app_path)
```

Copy an installed app's `sce_sys/pic0.png` to `ur0:appmeta/<TITLEID>/pic0.png`. It works the
same way as `Extended.copyIconToAppmeta`, including the notes above.

**Usage example:**
```lua
local ok, copied = pcall(Extended.copyPicToAppmeta, "ux0:/app/" .. titleid)
if ok and copied then
    bg = Graphics.loadImage("ur0:/appmeta/" .. titleid .. "/pic0.png")
end
```

**Parameters**

| Parameter | Description |
|---|---|
| app_path | The app's folder, for example `"ux0:/app/PCSE00023"`. |

**Returns** `true` if the image was copied or is already in `ur0:appmeta`, otherwise `false`.

*Used in RetroFlow* for Vita game and homebrew backgrounds.

### Extended.cropImage()

```
int Extended.cropImage(int image, int x, int y, int width, int height)
```

Create a new image from a rectangle of an existing image.

**Usage example:**
```lua
local full = Graphics.loadImage("ux0:data/cart.png")
local label = Extended.cropImage(full, 16, 24, 128, 128)
Graphics.freeImage(full)
```

**Parameters**

| Parameter | Description |
|---|---|
| image | An image from `Graphics.loadImage` or similar, in the default 32-bit RGBA format. |
| x | Left edge of the rectangle, in pixels. |
| y | Top edge of the rectangle, in pixels. |
| width | Width of the rectangle. |
| height | Height of the rectangle. |

**Returns** A new image. Free it with `Graphics.freeImage` when done. The source image is
unchanged and still needs freeing separately. Raises an error if the rectangle isn't inside the
image.

*Used in RetroFlow* to cut the label out of PICO-8 cartridges as a background.

### Extended.installAppWithRif()

```
int Extended.installAppWithRif(string app_path, string rif_path)
```

Copy a license file to `ux0:license/<file name>`. Despite the name, **it doesn't install
anything**, and `app_path` isn't used. Not used by RetroFlow.

**Parameters**

| Parameter | Description |
|---|---|
| app_path | Not used. |
| rif_path | The `.rif` license file to copy. |

**Returns** Always `0`.

### Extended.installAppWithRifHead()

```
int Extended.installAppWithRifHead(string app_path, string rif_path)
```

Copy a license file to `ux0:license/<file name>`, then call `sceAppMgrLoadExec(app_path)`. Not
used by RetroFlow.

**Parameters**

| Parameter | Description |
|---|---|
| app_path | Passed to `sceAppMgrLoadExec`. |
| rif_path | The `.rif` license file to copy. |

**Returns** The result of `sceAppMgrLoadExec`.

---

## System

### System.installVpk()

```
bool System.installVpk(string filename)
```

Extract a `.vpk` and install it with the promoter. It waits until the install finishes.

**Usage example:**
```lua
local ok, err = System.installVpk("app0:payloads/RetroFlow Adrenaline Launcher.vpk")
```

**Parameters**

| Parameter | Description |
|---|---|
| filename | The `.vpk` file. |

**Returns** `true`, or `false, message` if extraction fails or unsafe mode is off.

Notes:
- Requires unsafe mode.
- It extracts to `ux0:data/temp/RetroFlow/install/app`, deleting that folder first. The folder
  name is fixed, even for other apps.
- Extraction happens before the unsafe mode check, so without unsafe mode the files are still
  extracted before it returns `false`.

*Used in RetroFlow* to install its Adrenaline launcher app.

### System.recursiveDelete()

```
void System.recursiveDelete(string path)
```

Delete a folder and everything in it. Not used by RetroFlow.

**Usage example:**
```lua
System.recursiveDelete("ux0:data/MyApp/temp")
```

**Parameters**

| Parameter | Description |
|---|---|
| path | The folder to delete. |

Notes:
- Requires unsafe mode; raises an error otherwise.
- Paths inside the folder are limited to 511 characters. Longer ones are cut short, and those
  files aren't deleted.

---

## Sound

Two additions to the `Sound` module:

- [A sound effect player](#soundopeneffect) for short sounds such as menu clicks.
- [Song position](#song-position): reading and changing the playback position of a song opened
  with `Sound.open`, for building a music player.

### Sound effects

A separate player for short sound effects. It doesn't affect `Sound.open`, `Sound.play` or the
other `Sound` functions.

An effect is decoded once into memory. Playing it then needs no file access and no decoder
start-up. All effects share one audio port, which stays open and plays silence when idle. This
avoids the pops a new port caused on every click.

### Sound.openEffect()

```
int Sound.openEffect(string filename)
```

Load a short sound effect into memory.

**Usage example:**
```lua
if Sound.openEffect then
    local ok, click_fx = pcall(Sound.openEffect, "app0:/DATA/click.ogg")
end
```

**Parameters**

| Parameter | Description |
|---|---|
| filename | Any format `Sound.open` supports. It's decoded to 48 kHz mono, capped at 5 seconds, with trailing silence trimmed. |

**Returns** An effect id. Opening the same file again returns the same id, even after the script
restarts. Raises an error if the file can't be decoded or 8 effects are already loaded.

Effects are never freed.

*Used in RetroFlow* for the click sound, when the eboot has it.

### Sound.playEffect()

```
void Sound.playEffect(int id)
```

Play a sound effect without waiting for it to finish.

**Usage example:**
```lua
Sound.playEffect(click_fx)
```

**Parameters**

| Parameter | Description |
|---|---|
| id | An effect id from `Sound.openEffect`. An unknown id is ignored. |

Notes:
- Up to 4 effects can play at once; a fifth replaces the oldest. Requests beyond 16 waiting at
  once are dropped.
- Effects play at full volume (0 dB) and can't be stopped or looped.

*Used in RetroFlow* for the click sound. With an older eboot, RetroFlow uses `Sound.play`
instead.

### Song position

These work with songs from `Sound.open` and `Sound.play`, in **Ogg Vorbis** and **MP3** files.
For other formats `Sound.getTime` and `Sound.getLength` return `nil`, and `Sound.jumpToTime`
does nothing.

The song's audio thread does the seeking and keeps the position up to date, so these calls
return straight away and are cheap enough to call every frame. `Sound.jumpToTime` reports the
new position at once; the audio follows when the seek finishes. Seeks are exact, including in
variable bitrate MP3s. On a PS Vita most take under 50 ms; a long jump forward in a large MP3
can take up to about 300 ms, because mpg123 has to step through the frames in between.

`Sound.getVolume`, useful for a volume display, is part of upstream lpp-vita.

**Usage example** (a progress bar and seek controls):
```lua
Sound.init()
local song = Sound.open("ux0:/data/MyApp/music/track.ogg") -- or an .mp3
Sound.play(song, false)
local oldpad = Controls.read()

while true do
    local pad = Controls.read()
    local t = Sound.getTime(song)
    local len = Sound.getLength(song)

    -- Only on a new press: holding the button would jump on every frame
    if Controls.check(pad, SCE_CTRL_RIGHT) and not Controls.check(oldpad, SCE_CTRL_RIGHT) and t then
        Sound.jumpToTime(song, t + 10)
    end
    oldpad = pad

    Graphics.initBlend()
    Screen.clear()
    if t and len then
        Graphics.debugPrint(20, 20, string.format("%d:%02d / %d:%02d",
            math.floor(t / 60), math.floor(t % 60), math.floor(len / 60), math.floor(len % 60)),
            Color.new(255, 255, 255))
        Graphics.fillRect(20, 20 + 920 * t / len, 60, 80, Color.new(80, 160, 255))
    end
    Graphics.termBlend()
    Screen.flip()
end
```

### Sound.getTime()

```
number Sound.getTime(int song)
```

Get the playback position of a song.

**Usage example:**
```lua
local seconds = Sound.getTime(song)
```

**Parameters**

| Parameter | Description |
|---|---|
| song | A song from `Sound.open`. |

**Returns** The position in seconds, with a fractional part (for example `30.982`), or `nil` if
the format doesn't support it.

Notes:
- `0` before the song is played, unless `Sound.jumpToTime` was called first.
- The value doesn't change while the song is paused.
- When a song that isn't looping finishes, it stays at the song's length.
- A looping song goes back to `0` when it wraps.

### Sound.getLength()

```
number Sound.getLength(int song)
```

Get the length of a song.

**Usage example:**
```lua
local len = Sound.getLength(song)
```

**Parameters**

| Parameter | Description |
|---|---|
| song | A song from `Sound.open`. |

**Returns** The length in seconds, or `nil` if the format doesn't support it. When a song
finishes playing, its length is set to where it actually ended.

When the length is known:
- **MP3:** straight after `Sound.open`. It comes from the file's Xing/Info header, or for
  constant bitrate files from the frame size measured at the start of the file. It's within a
  few hundredths of a second of the real length. VBRI files and variable bitrate files without
  a header are read in full to measure it, which takes longer to open.
- **Ogg:** once the song has started playing; until then it's `nil`.

### Sound.jumpToTime()

```
void Sound.jumpToTime(int song, number seconds)
```

Move the playback position of a song.

**Usage example:**
```lua
Sound.jumpToTime(song, 90)          -- go to 1:30
Sound.jumpToTime(song, 0)           -- back to the start
```

**Parameters**

| Parameter | Description |
|---|---|
| song | A song from `Sound.open`. |
| seconds | The new position. Values below `0` become `0`, and values past the end stop at the end. |

Notes:
- Works while the song is playing or paused. A paused song stays paused at the new position.
- Called before `Sound.play`, the song starts from that position.
- Jumping to the end of a song that isn't looping makes it finish, the same as reaching the end
  normally.
- Seeking uses sample positions, so the position is exact.

---

## Database

### Database.execQueryExtended()

```
table Database.execQueryExtended(int db, string query)
```

Run an SQL query and return its rows. The result is the same as `Database.execQuery`; the only
difference is that the argument count is checked even in builds with `-DSKIP_ERROR_HANDLING`.

**Usage example:**
```lua
local db = Database.open("ur0:shell/db/app.db")
local rows = Database.execQueryExtended(db,
    "SELECT titleId, title FROM tbl_appinfo_icon WHERE titleId LIKE 'PCS%'")
Database.close(db)
for _, row in ipairs(rows) do
    print(row.titleId, row.title)
end
```

**Parameters**

| Parameter | Description |
|---|---|
| db | A database from `Database.open`. |
| query | The SQL query. |

**Returns** An array of rows. Each row is a table of column name to value; values are strings,
or `nil` for SQL `NULL`. Raises an error with SQLite's message if the query fails.

*Used in RetroFlow* to find installed Vita games in the system app database.

---

## CopyIcons module

`source/luaCopyIcons.cpp` defines `CopyIcons.copyDecryptedIcon(app_path)` and
`CopyIcons.copyDecryptedPic(app_path)`. Its set-up function (`LuaCopyIcons_init`) is never
called, so there is no `CopyIcons` table in Lua. Use `Extended.copyIconToAppmeta` and
`Extended.copyPicToAppmeta`, which call the same library functions.

---

## Changes to existing behaviour

### PNG loading is faster

`Graphics.loadImage` and `Graphics.loadImageAsync` read a PNG file with one read and decode it
from memory. vita2d's loader reads the file in many small pieces, and each one is a separate
memory card read.

- The resulting images are the same.
- Files over 32 MB, or anything the memory decoder can't handle, fall back to vita2d's own loader.
- BMP and JPEG loading is unchanged.

### A failed asynchronous load returns no image

If `Graphics.loadImageAsync` is given a file that isn't BMP, JPEG or PNG, or the image can't be
decoded, `System.getAsyncResult()` returns no value. Before, a failed PNG decode returned an
image handle with no texture, which crashed when drawn.

On success, `System.getAsyncResult()` returns the image handle as a string, so convert it with
`tonumber()` before using or freeing it. `tonumber()` raises an error when given no value, so
check the result first, or call it inside `pcall` as RetroFlow does:

```lua
local result = System.getAsyncResult()
local image = result and tonumber(result)
if image then
    -- use the image, and free it with Graphics.freeImage when done
end
```

### Paths passed to Graphics.loadImageAsync

This is upstream behaviour, but easy to miss: the path is used as a `printf` format string, so a
`%` in a file name must be doubled. `gsub` returns two values, so store the result first;
passing it straight to `Graphics.loadImageAsync` gives it two arguments and raises an error.

```lua
local escaped = path:gsub("%%", "%%%%")
Graphics.loadImageAsync(escaped)
```

### Sound.open with MP3 files

- **More MP3s open.** Upstream only accepts MP3s that start with an ID3 **v2.3** tag. Files with
  ID3 v2.2 or v2.4 tags, with no tag, or with other data before the first audio frame failed with
  "unknown audio file format." These now open.
- **Opening is quick.** Upstream reads the whole MP3 file when opening it. Now only the tags and
  the start of the audio are read, apart from the rare files described under
  [Sound.getLength](#soundgetlength). On a PS Vita, MP3s open in about 60–180 ms.
- **Tags are read safely.** Upstream could crash on an ID3v2 tag with no artist or title, and
  could read past the end of long or ID3v1 fields. Missing fields are now empty strings; ID3v1 is
  used when ID3v2 lacks a field.
- **Known limit:** ID3 tags written with "unsynchronisation" (rare; about 1 file in 5,000 in a
  test library) can give a cut-short title or a missing artist. The audio is unaffected.

### Audio files are read with a larger buffer

`Sound.open` and the audio threads read audio files through a 64 KB buffer instead of the 1 KB
default. Decoders read in small pieces, and each piece was a separate memory card read. Seeking in
MP3s became practical: most jumps take under 50 ms. Each song handle that's open uses 64 KB more memory.

### Sound.close frees finished songs

Upstream, `Sound.close` only frees a song while it is playing. A song that finished playing, or
was never played, stayed in memory with its file open. Now `Sound.close` frees it in every case,
and a finished song's audio buffers are freed as soon as it ends.

Close each song once. A second `Sound.close` on the same handle, or any other call on a closed
handle, now uses freed memory and can crash. Upstream that was harmless only because nothing was
freed.

```lua
local song = Sound.open("ux0:/data/MyApp/music/track1.ogg")
Sound.play(song, false)
-- ... later, whether or not it has finished:
Sound.close(song)
song = nil
```

### Start-up

- The `Extended` table is created before `index.lua` runs.
- `index.lua` is loaded under the name `app0:/index.lua`, so errors show as
  `[string "app0:/index.lua"]:LINE: message` with the real line number.

---

## Faster cover loading

Covers load about **2.3 times faster** than with the upstream engine and earlier RetroFlow
versions. Measured on a PS Vita while scrolling RetroFlow's cover view:

| | per cover | covers per second |
|---|---|---|
| before | about 75 ms | 8.9 |
| after | about 27 ms | 20.8 |

There are two parts, one in this engine and one in RetroFlow.

**Engine** ([lpp-vita commit 2c9567e](https://github.com/jimbob4000/lpp-vita/commit/2c9567e)):
- `Graphics.loadImageAsync` and `Graphics.loadImage` read each PNG with one memory card read, as
  described under [PNG loading is faster](#png-loading-is-faster). This was most of the gain.
- `Extended.getPNGDimensions` reads the PNG header in one read instead of four. It runs on the
  main thread, where each memory card read can wait behind the cover loader's reads. This
  removed the frame drops when scrolling the flat view.

**RetroFlow** ([RetroFlow commit 5dd1c99](https://github.com/jimbob4000/RetroFlow-Launcher/commit/5dd1c99),
`src/addons/threads.lua`):
- When a cover finishes loading, the next one starts in the same frame. Before, the loader
  thread sat idle until the next frame.
- `System.doesFileExist` is called only when a load fails, rather than for every cover. Each
  call costs a few milliseconds on the main thread.

The cover loader's update step, simplified:

```lua
function Threads.update()
    if System.getAsyncState() == 0 then return end   -- a load is still running
    if Task then
        local result = System.getAsyncResult()
        local image = result and tonumber(result)
        if not image and not System.doesFileExist(Task.Path) then
            -- the file is gone; retry or drop the task
        end
        -- store or free the image ...
        Task = nil
    end
    if #Queue > 0 then                                -- start the next load straight away
        Task = table.remove(Queue, 1)
        local escaped = Task.Path:gsub("%%", "%%%%")
        Graphics.loadImageAsync(escaped)
    end
end
```

A related RetroFlow fix,
[commit 449417d](https://github.com/jimbob4000/RetroFlow-Launcher/commit/449417d), stops
cover images leaking by converting `System.getAsyncResult()` with `tonumber()` before checking
or freeing it.

---

## Credits

- **cy33hc** for the SFO reading (from [vita-launcher](https://github.com/cy33hc/vita-launcher))
  and [copyicons](https://github.com/cy33hc/copyicons).
- **Rinnegatamante** and the Lua Player Plus Vita contributors.
