# Claire's daily life

Long blocks, plain data in `port/game/claire_life.c`.

| Time | Place | Front door |
|---|---|---|
| 00:00-06:00 | asleep in bed | locked |
| 06:00-07:30 | in front of her house | locked |
| 07:30-09:00 | at home (kitchen, table) | open |
| 09:00-12:00 | at the inn | locked |
| 12:00-16:00 | at home (table, books, kitchen) | open |
| 16:00-17:00 | on the beach | locked |
| 17:00-19:00 | at home | open |
| 19:00-22:00 | at home, evening | locked |
| 22:00-24:00 | asleep | locked |

When it rains or snows she stays at home all day (the door still follows the clock).
Pressing Cross at a locked door shows a message instead of opening it.

## Dialogue stages
0 stranger (< 400), 1 friend (< 400..900), 2 fond (< 1500), 3 in love (>= 1500), 4 married
(`HMBTN_FLAG_CLAIRE_MARRIED`). Every line is plain ASCII that fits the original font; the test encodes all of them.

## In the village
From 09:00 to 12:00 Claire stands on the inn terrace (area 48) and from 16:00 to 17:00 on the beach (area 56), drawn as a world sprite
like the villagers. Positions were read from the original terrain with the map dump.
