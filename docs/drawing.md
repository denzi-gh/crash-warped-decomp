# Drawing objects and the main loop

`src/game/80011628.c` holds `main` and the loop that runs once for each picture. `src/game/8001B0BC.c` decides which
objects are drawn and hands them on as requests. The shared types are in `include/graphics.h` and `include/objects.h`.
This lists what their names rest on.

## Pictures of an object

`Object.animation` points at one of these. The first byte tells the kind.

| Name | Value | Evidence |
| --- | --- | --- |
| `ANIMATION_MODEL` | 1 | func_8001B7A0 opens a model and one or two frames of points for it |
| `ANIMATION_SPRITE` | 2 | one `Texture` for each frame |
| `ANIMATION_TEXT` | 4 | func_8001C824 fills in the text with `sprintf` |
| `ANIMATION_SPRITES` | 5 | several textures for each frame, their number is `partCount` |

| Name | Evidence |
| --- | --- |
| `Font.glyphs` | func_8001C3F8 takes the glyph `letter - ' '` |
| `Glyph.width`, `Glyph.height` | func_8001C3F8 moves on by the first after a letter and by the second for a new line |
| `Glyph.color` | func_800192F8 multiplies the bytes 0 to 2 with the colours of the object or copies them (0x800194E4), byte 3 goes into the code of the primitive |
| `Sprite.color` | func_80019180 copies it to `r0`, `g0`, `b0` and `code` of the primitive (0x80019204, 0x8001920C) |
| `ObjectUnk020.colors` | func_800192F8 multiplies the colour of a glyph with these four, one for each corner |

## Requests

| Name | Evidence |
| --- | --- |
| `DrawRequest.chunk` | func_8001B7A0 puts each request in front of the list `DrawBuffer.chunks`, func_8003F3AC gets the start of the list |
| `ModelRequest`, `SpriteRequest`, `SpritesRequest` | 0x70, 0x2C and 0x30 bytes, taken from `DrawBuffer.freeChunk` |
| `ModelRequest.frames` | two frames when the picture lies between them |
| `TextRequest` | func_8001166C goes through the list and draws each text with func_8001C824 |
| D_80060A98, D_80060A9C | requests that func_8001CD80 draws on their own, each into an area with its own `DRAWENV` |

## Variables of `main`

| Name | Evidence |
| --- | --- |
| D_80060878 | lies in front of D_8006087C, which func_8001166C reaches through `$gp`, and files keep their order. func_80011F68 loads it with its full address |
| `_stacksize`, `_ramsize` | names from Sony's start code. They lie between D_8006087C and D_80060888, both of this file, so the game sets them itself: 4,096 bytes for the stack, 2 MB in all |

## Tables of functions

`Object.unk120` holds three numbers that choose how an object is drawn.

| Table | Chosen by | Goes to | Evidence |
| --- | --- | --- | --- |
| D_8005C1B0 | bits 0 to 7 | called at once | func_8001B630 passes body, rotation, scale and model, all four functions in it save these four registers |
| D_8005C1F0 | bits 0 to 7 | `DrawRequest.unk04` | where it is empty, in rows 0 and 1, func_8001B630 takes the number in `unk380` or `unk384` |
| D_8005C230, D_8005C250 | bits 16 to 23 | `ModelRequest.unk28`, `unk2C` | `lighting` in func_8001B7A0 |
| D_8005C2F8, D_8005C270 | bits 8 to 15 | `DrawRequest.unk08`, `unk0C` | the number in func_8001B7A0, see below. Models use the row of the number for one frame and the next row between two frames |

| Animation | Number for D_8005C2F8 and D_8005C270 |
| --- | --- |
| sprite | bits 8 to 15. For 0: 4 if bits 0 to 7 are 6 or 13, otherwise `UNK1A20->unk37C` |
| several sprites | always 2 |
| model | bits 8 to 15, for 0 `UNK1A20->unk36C`. With `lighting` 3 or 4 always 6. 14 and 30 become 6 depending on `unk378`, the object and its height |

The tables have 16, 16, 8, 8, 34 and 34 rows. That each one ends where the next one starts is assumed: the code loads the
start of each table, but checks no number. Most functions in them start inside of a longer piece of assembly.

## Text codes

func_8001C3F8 reads them, `~` starts a code.

| Code | Effect |
| --- | --- |
| `~c1`, `~c0` | value of the parameter `isShaded` of func_800192F8 |
| `~p` and a digit | leaves out the next letter when that number on the stack is 1, for the plural |
| `~sx`, `~sy`, number, `~` | size of the letters, 400 at the start |
| `~x`, `~y`, number, `~` | moves the place |
| `~l` | one line down, same column |
| `~n`, `~%`, line feed | new line |
| `&` | ends the text |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| func_8001166C | prints `dead\n` (0x8006088C) when D_80068E98.unk0A4 is 0x200, 0x300 or 0x400 outside of level 2, then goes to level 59 | proven, that the lives are used up is assumed |
| func_8001166C | the first level is 60 | proven |
| D_80060878 | nothing ever writes it. With another value than 0, func_80011F68 would not enter the four functions for triangles and quads | proven, a switch from development is assumed |
| func_8001B7A0 | when it adds the direction of the light to the direction of the view, it adds z to y | the code is proven, that it is a mistake is assumed |
| func_8001CA68 | tests for state 4 in a place that only state 3 reaches | proven |
| func_8001C824 | writes the filled in text into 200 bytes without a check | proven |
| D_8005C270 | the functions in rows 12, 13, 16 and 17 read `unk64` and `unk68` of the request, those in rows 28 and 29 write three numbers to the address in `unk68` (0x80040BFC). func_8001B7A0 sets these fields only for 10, 14, 18, 22, 26 and 30 | proven, that no object uses these rows is assumed |
| func_8001CD80 | reads D_80065C90 by its distance from 0x800676B0, so both are one variable, see [camera.md](camera.md) | proven |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_8001166C | 168 unknown bytes on the stack, `unk19C` and `unk364` are reached through their own address, see [camera.md](camera.md) |
| func_8001B7A0 | 24 unknown bytes on the stack |
| func_8001C3F8 | 24 unknown bytes on the stack |
