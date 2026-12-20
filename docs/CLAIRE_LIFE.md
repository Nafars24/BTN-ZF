# Claire's daily life (custom areas)

Claire lives in `claire_home` (garden) and `claire_house` (interior). The code is in
`port/game/claire_life.{h,c}` (schedule, dialogue, walking state) and `port/game/npc_path.{h,c}`
(routes on the walk mask); `port/graphics/scene_preview.c` draws her and runs the conversation.

* She is placed by the game clock (`weekday`, hour, minute) and the weather. If the player is in the area she
  walks between her places along the walk mask; if the player enters later she is already where she should be.
  When a stop begins less than 25 game minutes ago and her previous stop was in another area, she is seen
  coming in through the door / from the road instead.
* Rain, storm, snow and blizzard use the rainy schedule (she stays home).
* Away stops (inn, beach, village) have no place in the custom areas: she simply is not there.
* Talking: stand within about 130 pixels and press Cross. She turns to the player; the line uses the original
  message box. The first conversation of the day sets the village's talk flags, so the normal dawn
  update adds affection (same rule as the original girls). Asleep she mumbles and gives nothing.
* Stage of her lines by affection: below 400, 400 to 1099, 1100 and more.

## Schedules (24h clock; weekday 0 = Sunday)

| Time  | Mon-Sat | Sunday | Rain |
|-------|---------|--------|------|
| 00:00 | bed | bed | bed |
| 06:30 | kitchen | | |
| 07:00 | | | kitchen |
| 07:30 | table | kitchen | |
| 08:00 | | | table |
| 08:15 | doorstep | | |
| 08:30 | | table | |
| 09:00 | flower garden | | bookshelf |
| 09:30 | | doorstep | |
| 10:00 | inn (away) | village (away) | |
| 12:00 | | | kitchen |
| 13:00 | | | table |
| 14:00 | mailbox | | bookshelf |
| 14:30 | flower garden | | |
| 15:00 | | flower garden | |
| 16:30 | road | | |
| 17:00 | | bookshelf | |
| 17:30 | beach (away) | | |
| 18:30 | | kitchen | kitchen |
| 18:45 | kitchen | | |
| 19:30 | | table | table |
| 19:45 | table | | |
| 20:30 | bookshelf | bookshelf | bookshelf |
| 22:00 | bed | | bed |
| 22:30 | | bed | |

The tables are `normal_day`, `sunday` and `rainy_day` at the top of `claire_life.c`; coordinates of each
place are in the `spots` table (backdrop pixels of the two areas).
