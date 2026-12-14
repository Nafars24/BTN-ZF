# Story scenes (Back To Nature Reborn)

Custom scenes live in `port/game/story.c` as small step tables (`OP_SAY`, `OP_PLACE`,
`OP_WALK`, `OP_WAIT`, `OP_HIDE`, `OP_FLAG`, `OP_END`). Positions are relative to where the
player stood when the scene began. Text is plain ASCII (A-Z a-z 0-9 `. , ? ! - : ; ( ) ' "`)
and is encoded to the original font's glyph codes, wrapped to 30 characters per line and
4 lines per page. Other characters become spaces.

First scene: Claire's arrival. Beach (area 56), summer day 13, once (village flag
`HMBTN_ORIGINAL_VILLAGE_FLAGS + 1`).

Claire's temporary sprite is read from `custom/claire/` next to the game data
(strips format, villager 37). Art taken from original discs must stay out of Git.
