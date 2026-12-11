# RetroFlow extensions to Lua Player Plus Vita

This fork adds Lua functions and a few behaviour changes to
[Lua Player Plus Vita](https://github.com/Rinnegatamante/lpp-vita) for
[RetroFlow Launcher](https://github.com/jimbob4000/RetroFlow-Launcher). Everything else works as
described in the [official documentation](https://rinnegatamante.github.io/lpp-vita/).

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
count raise a Lua error on a wrong count (unless the eboot is built with
`-DSKIP_ERROR_HANDLING`). RetroFlow calls the ones that read game files through `pcall`.

### Extended.extractSfoPSPX(path)

Reads the `PARAM.SFO` of a PSP or PS1 game without extracting any files.

- **path**: a `.iso`, a compressed ISO (CSO, ZSO or DAX, detected from the file header) or an
  `EBOOT.PBP` (detected by the `.pbp` extension).
- **Returns**: a table, or `nil` if the file isn't supported or has no SFO. Each key is present
  only if the SFO has a value for it: `TITLE`, `CATEGORY`, `DISC_ID`, `DISC_VERSION`, `REGION`,
  `PSP_SYSTEM_VER`.

```lua
local ok, sfo = pcall(Extended.extractSfoPSPX, "ux0:pspemu/ISO/game.iso")
if ok and sfo then
    print(sfo.TITLE, sfo.DISC_ID)
end
```

RetroFlow uses it to name and identify PSP and PS1 games during a scan.

### Extended.pspGetPic1(path, dest_path)

Extracts `PIC1.PNG` (the background image) from a PSP game.

- **path**: a `.iso` or a compressed ISO (CSO, ZSO or DAX). `EBOOT.PBP` isn't supported.
- **dest_path**: where to write the PNG. Missing parent folders are created.
- **Returns**: `true` if the file was written, otherwise `false`.

```lua
if Extended.pspGetPic1(game_path, "ux0:data/MyApp/pic1.png") then
    local bg = Graphics.loadImage("ux0:data/MyApp/pic1.png")
end
```

RetroFlow uses it for PSP game backgrounds.

### Extended.crc32(data [, previous_crc [, as_hex]])

Standard CRC-32 (the polynomial used by zlib and PNG) of a Lua string.

- **data**: the string to checksum.
- **previous_crc** (optional): the result of an earlier call, to checksum a file in pieces.
- **as_hex** (optional): `true` returns an 8-character lowercase hex string instead of a number.
- **Returns**: the CRC as an integer, or as a hex string.

Lua integers are 32-bit signed on the Vita, so the integer can be negative. Use
`crc % 0x100000000` before formatting it:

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

RetroFlow uses it to identify ROMs, including files inside `.zip` archives.

### Extended.crc32File(path)

CRC-32 of a whole file, read in 4 KB pieces in C.

- **Returns**: an 8-character lowercase hex string, or `nil, "Error opening file"`.

```lua
local crc = Extended.crc32File("ux0:app/PSPEMUCFW/sce_module/adrenaline_user.suprx")
```

RetroFlow uses it to check which Adrenaline modules are installed.

### Extended.archiveGetContents(path)

Lists the entries of a `.zip` file.

- **path**: a file ending in `.zip` (any case). Other archive types aren't supported.
- **Returns**: an array of entry names, including folders, in the order they're stored. Returns
  `nil` for other extensions or a zip that can't be opened.

```lua
local names = Extended.archiveGetContents("ux0:data/RetroFlow/ROMS/game.zip")
if names and #names == 1 then
    print("single file: " .. names[1])
end
```

RetroFlow uses it to look inside zipped ROMs.

### Extended.getPNGDimensions(path)

Reads a PNG's width and height from its header, without loading the image.

- **Returns**: `width, height`, or `nil, message` if the file can't be opened or isn't a PNG.
- It reads only the first 24 bytes of the file in a single read.

```lua
local w, h = Extended.getPNGDimensions(cover_path)
if w then
    local scale = 128 / h
end
```

RetroFlow uses it to size covers of mixed shapes in the flat view.

### Extended.executeUriNPXS(uri)

Opens a URI with `sceAppMgrLaunchAppByUri` (flag `0x40000`), the way system apps are opened.

- **Returns**: nothing.

```lua
Extended.executeUriNPXS("psgm:play?titleid=PCSE00023")
```

RetroFlow uses it to launch Vita games.

### Extended.loadFontIntoMemory(path)

Reads a font file into memory once.

- **Returns**: a font buffer handle, for use with `Extended.loadFontFromMemory`. Raises an error
  if the file can't be read.
- The buffer is never freed, because fonts made from it keep using it. Load each font file
  once and reuse the buffer.

### Extended.loadFontFromMemory(font_buffer)

Creates a font from a buffer made by `Extended.loadFontIntoMemory`. It works like a font from
`Font.load`, with all the `Font` functions.

- **Returns**: a font handle, with a starting size of 16. Raises an error if the buffer isn't a
  font buffer or the font can't be loaded.

Use it to create several fonts from one file without reading the file again:

```lua
local buffer = Extended.loadFontIntoMemory("app0:/DATA/font.woff")
fnt20 = Extended.loadFontFromMemory(buffer)
fnt25 = Extended.loadFontFromMemory(buffer)
Font.setPixelSizes(fnt20, 20)
Font.setPixelSizes(fnt25, 25)
```

RetroFlow loads all of its font sizes this way, in `index.lua` and `addons/recovery.lua`.

### Extended.copyIconToAppmeta(app_path) and Extended.copyPicToAppmeta(app_path)

Copy an installed app's `sce_sys/icon0.png` or `sce_sys/pic0.png` to
`ur0:appmeta/<TITLEID>/`, where the system keeps them. These come from
[copyicons](https://github.com/jimbob4000/copyicons), a fork of cy33hc's
[copyicons](https://github.com/cy33hc/copyicons) built as a library for this repo
(`libs/libcopyicons.a`).

- **app_path**: the app's folder, for example `"ux0:/app/PCSE00023"`. The last part must be the
  title ID (at most 9 characters).
- **Returns**: `true` if the image was copied or already exists in `ur0:appmeta`, otherwise
  `false` (for example, if the app has no such image).
- Before copying, the library tries to mount the app's `sce_pfs` through
  `shellUserMountById`. That function is provided by VitaShell's kernel module, so this repo
  links a stub (`source/include/extended/copyicons_compat.c`) that always fails. The copy then
  goes ahead without the mount.

```lua
if not System.doesFileExist("ur0:/appmeta/" .. titleid .. "/icon0.png") then
    if Extended.copyIconToAppmeta("ux0:/app/" .. titleid) then
        icon_path = "ur0:/appmeta/" .. titleid .. "/icon0.png"
    end
end
```

RetroFlow uses them when an app has no icon or background in `ur0:appmeta`.

### Extended.cropImage(image, x, y, width, height)

Creates a new image from a rectangle of an existing image.

- **image**: an image from `Graphics.loadImage` or similar, in the default 32-bit RGBA format.
- **x, y, width, height**: the rectangle, in pixels. It must lie inside the image, otherwise an
  error is raised.
- **Returns**: a new image. Free it with `Graphics.freeImage` when done. The source image is
  unchanged and still needs freeing separately.

```lua
local full = Graphics.loadImage(cart_path)
local label = Extended.cropImage(full, 16, 24, 128, 128)
Graphics.freeImage(full)
```

RetroFlow uses it to cut the label out of PICO-8 cartridges as a background.

### Extended.installAppWithRif(app_path, rif_path)

Not used by RetroFlow, and not a complete install.

- It copies `rif_path` to `ux0:license/<file name>` and **returns `0` without installing
  anything**. `app_path` isn't used.

### Extended.installAppWithRifHead(app_path, rif_path)

Not used by RetroFlow.

- It copies `rif_path` to `ux0:license/<file name>`, then calls `sceAppMgrLoadExec(app_path)`.
- **Returns**: the result of `sceAppMgrLoadExec`.

---

## System

### System.installVpk(path)

Extracts a `.vpk` and installs it with the promoter, then waits until it finishes.

- **Returns**: `true`, or `false, message` if extraction fails or unsafe mode is off.
- Requires unsafe mode.
- It extracts to `ux0:data/temp/RetroFlow/install/app`, deleting that folder first. The folder
  name is fixed, even for other apps.
- Extraction happens before the unsafe mode check, so without unsafe mode the files are still
  extracted before it returns `false`.

```lua
local ok, err = System.installVpk("app0:payloads/RetroFlow Adrenaline Launcher.vpk")
```

RetroFlow uses it to install its Adrenaline launcher app.

### System.recursiveDelete(path)

Deletes a folder and everything in it. Not used by RetroFlow.

- Requires unsafe mode; raises an error otherwise.
- **Returns**: nothing. Paths inside the folder are limited to 511 characters; longer ones are
  cut short and those files aren't deleted.

---

## Sound

A separate player for short sound effects such as menu clicks. It doesn't affect `Sound.open`,
`Sound.play` or the other `Sound` functions.

An effect is decoded once into memory. Playing it then needs no file access and no decoder
start-up. All effects share one audio port, which stays open and plays silence when idle. This
avoids the pops a new port caused on every click.

### Sound.openEffect(path)

- **path**: any format `Sound.open` supports. It's decoded to 48 kHz mono, capped at 5 seconds.
  Trailing silence is trimmed.
- **Returns**: an effect id. Opening the same path again returns the same id, even after the
  script restarts.
- At most 8 different effects. Raises an error if there are too many or the file can't be
  decoded.
- Effects are never freed.

### Sound.playEffect(id)

- Plays the effect without waiting. Up to 4 can overlap; a fifth replaces the oldest. Requests
  beyond 16 waiting at once are dropped.
- Plays at full volume (0 dB). Effects can't be stopped or looped.
- **Returns**: nothing. An unknown id is ignored.

```lua
if Sound.openEffect then
    local ok, click_fx = pcall(Sound.openEffect, "app0:/DATA/click2.ogg")
    if ok then
        Sound.playEffect(click_fx)
    end
end
```

RetroFlow plays its click sound this way when the eboot has it, and uses `Sound.play`
otherwise.

---

## Database

### Database.execQueryExtended(db, query)

Runs an SQL query and returns its rows, like `Database.execQuery`.

- **Returns**: an array of rows. Each row is a table of column name to value; values are strings,
  or `nil` for SQL `NULL`. Raises an error with SQLite's message if the query fails.
- The result is the same as `Database.execQuery`. The only difference is that the argument
  count is checked even in builds with `-DSKIP_ERROR_HANDLING`.

```lua
local db = Database.open("ur0:shell/db/app.db")
local rows = Database.execQueryExtended(db,
    "SELECT titleId, title FROM tbl_appinfo_icon WHERE titleId LIKE 'PCS%'")
Database.close(db)
for _, row in ipairs(rows) do
    print(row.titleId, row.title)
end
```

RetroFlow uses it to find installed Vita games in the system app database.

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
`%` in a file name must be doubled.

```lua
Graphics.loadImageAsync(path:gsub("%%", "%%%%"))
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
        Graphics.loadImageAsync(Task.Path:gsub("%%", "%%%%"))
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
