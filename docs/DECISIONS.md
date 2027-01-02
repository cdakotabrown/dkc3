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
## 5. Three projects, nothing built twice; the better version wins or a hybrid                  2026-12-25, by the user
The board ../dakotas-picks/docs/dkc-board.md and its rules (CLAUDE.md, "Sister projects"). "Prefer whichever version is better or more developed; where each is better at something, build a hybrid. Being the lead's is no reason by itself."
## 6. The repaired sound chip goes into this game's program                                     2026-12-25, by the user
"Decision 7 of ../dkc2 is accepted for this game too: the sound chip goes in as the board's MERGED line says when it is there." That decision is about where the knowledge of the chip's timing comes from
(../dkc2/docs/DECISIONS.md 7; pc/3rd/lakesnes/README.md there says it). Until the MERGED line is on the board nothing goes into the tree; then exactly that version, checked against this ROM first
(build/handoff/soundchip_dkc3.md has our measurements of both candidates). Saved states of before are refused afterwards unless the merged format reads them.
## 7. The rest is done by agents, five at once                                                  2026-12-31, by the user
"alright keep working swarm it". The limit of five stands (no other number was given); Fable agents as in decision 4. The parts: docs/TODO.md. This answers TODO's open question whether the players' features are begun.
