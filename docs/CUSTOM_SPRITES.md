# Custom sprites

Original PNG art for residents lives in `assets/custom/<name>/` with a `manifest.txt`
(villager id, size variants, facing map, frame files). The Windows installer copies it to
`custom/` next to the executable. Nothing here is taken from a disc.

- **F6** in game cycles: original art -> first variant -> second variant -> original.
- Saibara (villager 4) ships with `small` (44 px, matches the 320x240 world) and
  `large` (132 px) so the two scales can be compared.
- If a direction looks wrong, swap the `facing` lines in the manifest.
- `--skip-intro` (also the "(Skip Intro)" shortcuts) skips the opening cutscenes and starts at the farm.
