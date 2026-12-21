// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "FileItem.h"

#include <string>

// What the consoles page says about each system. Its startup sequence or TV ad plays
// beside it when the profile has one: console-intros/<name>.mp4, where <name> is the
// tile's label. The clips belong to their owners, so Omega doesn't ship any.
struct ConsoleIntro
{
  const char *name, *facts, *summary;
};
constexpr ConsoleIntro consoleIntros[] = {
    {"Amiga", "Commodore · 1985",
     "Custom chips gave it colors, stereo sound and multitasking years ahead of other home computers. "
     "Artists and musicians loved it, and so did players: Lemmings, Sensible Soccer and The Secret of "
     "Monkey Island all shone here."},
    {"Amstrad", "Amstrad · 1984",
     "The CPC came as one tidy package: keyboard, built-in tape or disk drive, and its own monitor. "
     "Just one plug to find, at a price families could manage. It was a favorite in Britain, France "
     "and Spain."},
    {"Arcade", "Coin-op · 1970s onward",
     "Where it all started, one quarter at a time. Pong filled the bars, Space Invaders and Pac-Man "
     "became a craze, and Street Fighter II put crowds around the cabinet again. These ran on "
     "hardware no home could match."},
    {"Atari 2600", "Atari · 1977",
     "The wood-grain console that brought cartridges into the living room. Space Invaders made it a "
     "must-have, and Pitfall! and Adventure showed how much could fit in a few kilobytes. About 30 "
     "million were sold."},
    {"Atari ST", "Atari · 1985",
     "A sharp 16-bit computer at a price that undercut the Macintosh. Built-in MIDI ports made it a "
     "fixture in recording studios. Dungeon Master was born here, and so was MIDI Maze, an early "
     "networked shooter."},
    {"Atari XL", "Atari · 1983",
     "The sleek second wave of Atari's 8-bit computers, compatible with the Atari 400 and 800 before "
     "them. Star Raiders made the family's name, and some of its chip designers went on to create the "
     "Amiga."},
    {"ColecoVision", "Coleco · 1982",
     "The arcade at home, closer than anyone had managed before. Donkey Kong came in the box and sold "
     "the machine by itself. An add-on even let it play Atari 2600 cartridges, which didn't please "
     "Atari."},
    {"Commodore 64", "Commodore · 1982",
     "Often named the best-selling single computer model ever. Its SID sound chip still has a "
     "following, and games like Impossible Mission, The Last Ninja and Maniac Mansion kept it alive "
     "for over a decade."},
    {"DOS", "Microsoft · 1981",
     "A blinking prompt and a world of games behind it. It ran Commander Keen, Monkey Island, "
     "Civilization and Doom, once you had freed up enough memory and picked the right sound card."},
    {"Game Boy", "Nintendo · 1989",
     "Four shades of green, four AA batteries and Tetris in the box. Rivals had color and backlights, "
     "but this one lasted all day and survived anything. Pokémon gave it a second life years later."},
    {"Game Boy Advance", "Nintendo · 2001",
     "Super Nintendo style games in your pocket, on a 32-bit processor. It had Metroid Fusion, "
     "Advance Wars, Golden Sun and The Minish Cap, and still played your old Game Boy cartridges."},
    {"Game Boy Color", "Nintendo · 1998",
     "The Game Boy in color at last, and able to tint the older games too. Pokémon Gold and Silver, "
     "the Zelda Oracle games and Wario Land 3 were its stars."},
    {"MSX", "Microsoft and ASCII · 1983",
     "Not one computer but a shared standard, built by Sony, Panasonic, Philips and many more, so the "
     "same games ran on all of them. It was huge in Japan, and Metal Gear began here."},
    {"Master System", "Sega · 1986",
     "Sega's 8-bit answer to the NES. It lost in America but won over Europe and Brazil, where it "
     "stayed on sale for decades. Alex Kidd, Phantasy Star and Wonder Boy III are the ones to try."},
    {"Mega CD", "Sega · 1991",
     "Known as the Sega CD in America, it gave the Genesis a disc drive, CD music and grainy full-"
     "motion video. Sonic CD, Snatcher and Lunar are the reasons to own one. Night Trap is the reason "
     "it's famous."},
    {"NeoGeo Pocket", "SNK · 1998",
     "A small handheld with a superb clicky stick, made by the Neo Geo arcade people. A color model "
     "soon followed. Its short life still gave us SNK vs. Capcom, Metal Slug and Sonic Pocket "
     "Adventure."},
    {"Nintendo (NES)", "Nintendo · 1983",
     "It brought home video games back in America after the crash. Super Mario Bros., The Legend of "
     "Zelda and Metroid all began here or on its Japanese twin, the Famicom. About 62 million were "
     "sold."},
    {"OpenBOR", "Senile Team and fans · 2004",
     "Beats of Rage began as a free Streets of Rage tribute, and its open-source engine became a kit "
     "for side-scrolling brawlers. Fans have used it to build hundreds of games starring heroes from "
     "comics, films and arcade classics. Each one here runs as its own Xbox program."},
    {"PC Engine", "NEC and Hudson · 1987",
     "Tiny, quick and a hit in Japan, with games on cards the size of a credit card. America knew it "
     "as the TurboGrafx-16. Bonk and a superb R-Type lead a library full of great shooters."},
    {"PC Engine CD", "NEC and Hudson · 1988",
     "The first CD-ROM drive for any games console. It brought voices, real music and cartoon scenes "
     "to games like Ys Book I & II, Gate of Thunder and Castlevania: Rondo of Blood."},
    {"PlayStation", "Sony · 1994",
     "Sony's first console made 3D, CDs and gaming itself feel grown up. Final Fantasy VII, Metal "
     "Gear Solid, Gran Turismo and Crash Bandicoot helped it become the first console to pass 100 "
     "million."},
    {"Sega 32X", "Sega · 1994",
     "A mushroom-shaped add-on that gave the Genesis two 32-bit processors. The Saturn was only "
     "months away, so just 40 or so games arrived. Virtua Racing Deluxe and Knuckles' Chaotix are the "
     "ones to see."},
    {"Sega Genesis", "Sega · 1988",
     "Called the Mega Drive nearly everywhere else. Fast, loud and full of attitude, it gave Nintendo "
     "a real fight with Sonic the Hedgehog, Streets of Rage, Gunstar Heroes and Phantasy Star IV."},
    {"Spectrum", "Sinclair · 1982",
     "The little rubber-keyed computer that taught Britain to code and to wait for tapes to load. "
     "Bedroom programmers filled it with Manic Miner, Jet Set Willy and Knight Lore, and an industry "
     "grew from there."},
    {"X68000", "Sharp · 1987",
     "A Japan-only dream machine in twin towers, with hardware close to the arcade boards of its day. "
     "It came with Gradius, and its versions of Final Fight and Street Fighter II were the envy of "
     "everyone else."},
    {"Xbox", "Microsoft · 2001",
     "Microsoft's first console, and the one you're using. It was the first with a hard disk in every "
     "box, and its built-in network port led to Xbox Live a year later. Halo made its name. Fable, "
     "Ninja Gaiden and Forza Motorsport followed."},
    {"Super Nintendo", "Nintendo · 1990",
     "Nintendo's 16-bit follow-up to the NES, known in Japan as the Super Famicom. It could spin and "
     "scale whole backgrounds for games like F-Zero and Super Mario Kart, and its sound chip gave "
     "Chrono Trigger and Final Fantasy VI their scores. About 49 million were sold."},
    {"Nintendo 64", "Nintendo · 1996",
     "The console that took Mario and Zelda into 3D. Its controller put an analog stick under your "
     "thumb, and four ports made GoldenEye 007 and Mario Kart 64 the games to bring friends over for. "
     "It kept cartridges when rivals moved to discs."}};

inline void AddConsoleIntro(CFileItem& item, const std::string& platform)
{
  for (const auto& intro : consoleIntros)
    if (platform == intro.name)
    {
      item.SetProperty("Xbox.Status", intro.facts);
      item.SetProperty("Xbox.Summary", intro.summary);
      item.SetProperty("game.preview", "special://profile/console-intros/" + platform + ".mp4");
    }
}
