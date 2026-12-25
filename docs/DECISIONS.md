# Decisions
Newest last. What the user decided before the first session is in `CLAUDE.md`.
## 1. Tools come from ../dkc2, not from the public repository                                  2026-12-24, by the lead
Because: the same kind of cartridge (HiROM, FastROM, 4 MiB, 2 KiB), already adapted and used there. DKC2's level jump was cut out of `tools/lua/random_input.lua`: its addresses belong to that game.
## 2. A translated program in which readable C replaces routine after routine                  2026-12-24, by the lead
The same way as ../dkc2 (its docs/DECISIONS.md 2 and 3), because its tools and runtime worked here at once: the first comparisons with Mesen2 were identical.
## 3. The whole game becomes readable C; a swarm of agents does it                              2026-12-24, by the user
"we need all the game decomped yes", "swarm it". The user asked for a Fable agent on the hardest problem: the object engine. The user gave no number; the lead keeps to about six agents, because the machine is shared.
## 4. Successors finish the put-aside work, five at once                                        2026-12-24, by the user
"use Fable subagents to finish up the work for our decomp and pc port". The limit of five at once (docs/TODO.md) stands. Order: engine, menu, enemies, scene, things; then items, anims, sound, kongs, world, parity.
