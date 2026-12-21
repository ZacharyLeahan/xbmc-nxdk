# Xbox user journeys

**On the physical Xbox, three presses opened Search and entering `don` took another 21.** From Play, A → A → Start → type and submit → A costs four fixed presses plus keyboard input and any launch prompts when the first result is the right one. The former route through Filter took **12** plus movement, text and prompts. Replaying the first recent game still takes **2** plus prompts.

[Measured counts](#measured-on-the-xbox) · [Agent queries](#ask-a-personal-agent) · [Home](#home) · [Three views](#three-views) · [Games](#games) · [Watch, Listen and Photos](#watch-listen-and-photos) · [Settings](#settings) · [Connections](#connections) · [Add-ons](#add-ons) · [Improvements](#what-changed) · [Review](#review)

## Measured on the Xbox

Physical 128 MiB Xbox, 720p Estuary, XODK 0.1.14. An IP KVM sent individual controller presses and Cam Link showed the result. The totals below include D-pad movement. They exclude test setup, waits and actions after the named result. Rows start at the stated focus. Build journeys06 covered All games search, browser QR and agent playback. Build journeys07 corrected the TV assessment and covered the media controller paths, library actions and SNES handoffs. We checked the adjusted Start hint against the scrolling synopsis on the same executable. The separate QA Home added Return to stable and Xbox add-ons between Play and Watch. Do not add those two steps to a standard Home.

| Journey | Observed path | Presses | Result |
|---|---|---:|---|
| Search All games from Home on Play | A → A → Start → enter `don` and submit | **24** | 47 matches out of 6,774. No launch. |
| Open search in Wall, Filmstrip or List | Start with the collection ready | **1** each | The keyboard retained the current term. |
| Cancel a search from List | Start → Down → A | **3** | Returned to 283 results for `do`. B alone deletes a character. |
| Launch an SNES game from Home on Play | A → Down → A → Start → enter `don` and submit → Right ×4 → A | **30** | 9 matches out of 1,102. The fifth opened Donkey Kong Country’s intro. |
| Get the Tailscale browser QR from Home on Play | Up → Right → A → Down → A → Down ×2 | **7** | The decoded URL matched the agent’s browser_url. |
| Play Babygirl (2024) from QA Home on Play | Down ×3 → A → Right ×2 → A | **7** | 4 to Watch, 3 from South Park to the movie. Playback advanced. |
| Start Sinatra’s second track from Home on Watch | Down → A → Right ×2 → A → Right → A → Down ×2 → A | **10** | 2 to Listen, then 8 from Genres to The Best Is Yet to Come. Measured before Listen put Albums first and moved Genres under More. |
| Try a video scan from Home on Play | Up → Right → A → Right ×2 → A → Down → Right → A | **9** | 6 to Library, 3 to the missing-source message. |
| Request a music scan from that message | A → Down → A | **3** | Dismissed the prompt, selected Scan for music and saw the request notification. |
| Find TV artwork from Library on Sources | Down ×2 → Right → Down → A | **5** | The result dialog reported zero additions. A dismissed it. |
| Open the save prompt from the highlighted SNES Rev 1 game | A | **1** | Resume slot 2 was selected. |
| Inspect both saved slots from that game | A → Down ×2 → A | **4** | Slot 2 and slot 1 were listed newest first. |
| Resume after inspecting both slots | B → A | **2** more | Back returned to Resume. A loaded slot 2 at Reptile Rumble. |

**What typing costs.** From OK on English QWERTY, Left → Down ×2 → Right ×2 → A enters D (6). Up → Right ×6 → A enters O (8). Down ×2 → Left ×3 → A enters N (6). Start submits (1). That’s **21 presses** for three letters and submit. The best next shortcut to investigate is reducing keyboard travel.

**Reliability matters.** On a separate run after movie and music playback the A and Start sequence landed on the console picker. An early Start during SNES loading did not open search. The log reported 7,854 ms to open the collection and 3,232 KiB free. White placeholders remained and the Xbox restarted around the next Start press. The log does not establish why. The successful SNES count above came from a fresh dashboard with a fully populated wall.

## Ask a personal agent

**Try “Which Turtles games do I have?”** The agent can return titles without touching the screen. **“Show those on TV”** changes the wall. **“Play the SNES one”** needs an unambiguous installed game and version. These phrases illustrate intent. They are not recordings of a particular assistant.

The Xbox speaks **JSON-RPC 2.0** on both routes. Read the two technical columns as alternatives. Never execute both versions of a launch.

- **Technical query** shows a browser method for authenticated `POST /jsonrpc`, or the MCP arguments when the capability is only on `POST /mcp`. Each arrow separates requests. A **Local** ID is an internal Kodi setting or button, with no exposed remote setter. **Input** methods send individual keys and require verified focus. They are unsuitable for blind automation.
- **MCP tool** uses `tool.action` shorthand. The tool name precedes the dot. Send the action inside `arguments`. A dash means the server advertises no dedicated MCP action for that journey. **Guide** phrases ask for instructions. Labels such as **Find only** limit what an agent can do. A controller walkthrough can go further.
- **IDs** come from actual results. Replace `$g` with a game ID, `$v` with a version index, `$title` with a matching title, `$m` with a movie ID, `$a` with an album ID and `$t` with a track ID. Replace the entire quoted placeholder with a number for version indexes, movie IDs and MCP album IDs. Browser folder IDs are strings. Repeat title alternatives inside the array for multiple matches. For platforms or launchers, follow up with `games.details` for each ID. Page through large results with offset and limit where supported.
- **Jobs** use a fresh nonempty `$r` request ID for a new task, the same ID for a retry and the returned `$j` job ID for polling. Only start an applicable job after a request. For an audit, advance offsets by 48 where needed. A waiting TV dialog needs the user. Check the outcome before promising a fix.
- **Pairing** starts only for an unpaired provider with an existing authenticated route. Poll using the returned `$s` setup ID. Otherwise begin at the TV. Never put passwords, bearer keys or pairing codes into chat.

### One query on both routes

Find games by title in one read without changing the TV. Pass query alone or combine it with filters such as platform. Use filter_values for suggestions. Avoid combining query with filters.title.

**Browser · POST /jsonrpc**

```json
{"jsonrpc":"2.0","id":1,"method":"Xbox.Games","params":{"action":"search","query":"Turtles"}}
```

**Agent · POST /mcp**

```json
{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"games","arguments":{"action":"search","query":"Turtles"}}}
```

Reuse the `Xbox.Games` example parameters as MCP `arguments` for the games tool. Use the connected host’s negotiated MCP headers. For the newer transport send `Mcp-Method: tools/call` and `Mcp-Name: games` for this example. Discover capabilities with `tools/list`. For a tool without an action, such as `thermals_history`, send just its parameters.

## How to count

These routes follow the Xbox source on the journey branch. The measured table above counts actual device input. The reference tables below give the cost from fresh focus, with typing and movement separated. They exclude load times. [Earlier Settings baseline](https://github.com/ZacharyLeahan/xbmc-nxdk/commit/e2f91ae9f15589efa8d5acf9e1090a4df071c30b).

- Start at the named screen with its first item focused, default Home entries visible, no playback and a populated library. Home starts on **Play**. Settings starts on **Games**. Returning to a remembered item can change the count.
- **→** means next step. Each direction, button or deliberate stick tilt costs one. **↓×3** costs three. A screen name in parentheses costs zero. **B** backs out one level in Kodi. External games have their own controls.
- **Move** means use the D-pad to highlight the named item. **+ moves** adds every such press across the row. **+ typing** includes keyboard navigation and submitting the text. **+ prompts** depends on the choices actually shown. Count phone taps separately.
- Stop at the result named on the left. Opening a picker, requesting a scan and seeing the finished result are different endpoints. Add rows only when their end and start screens match.

## Home

Use `Xbox.HomeSections` to get visible section IDs before calling `Xbox.OpenHomeSection`. Browser lists leave the TV alone. TV actions change the screen.

| I want to… | Path from Play on Home | Presses | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|
| See my recent games | Stay on Play | 0 | What did I play recently? | `Xbox.HomeGames {"collection":"recent"}`<br>MCP `{"action":"search","sort":"last_played","limit":12}` | `games.search` <br>Check history |
| Replay the first recent game | Right into Recently played → A | 2 + prompts | Play my most recent game. | `Xbox.HomeGames {"collection":"recent"}` → `Xbox.PlayHomeGame {"collection":"recent","id":"$g"}`<br>MCP `{"action":"search","sort":"last_played","limit":1}` → `{"action":"details","game_id":"$g"}` → `{"action":"launch","game_id":"$g"}` | `games.search` → `games.details` → `games.launch` <br>Check history |
| Browse consoles | A | 1 | Which consoles can I browse? | `Xbox.OpenHomeSection {"id":"games"}`<br>MCP `{"action":"filter_values","field":"platform"}` | `games.filter_values` <br>Related |
| See All games | A → A | 2 | Show all my games on TV. | `Xbox.Games {"action":"show_results"}` | `games.show_results` <br>TV |
| Browse Get games | A → Right → A | 3 | What can I download in Get games? | `Xbox.HomeGames {"collection":"get"}` | — <br>Browser list |
| Browse a specific console | A → Move to console → A | 2 + moves | Put Super Nintendo games on TV. | `Xbox.Games {"action":"show_results","filters":{"platform":["Super Nintendo"]}}` | `games.show_results` <br>Filtered wall |
| Browse movies and TV together | ↓ → A (Watch) | 2 | Open Watch on the TV. | `Xbox.OpenHomeSection {"id":"movies"}` | — |
| Open my music library | ↓×2 → A (Listen) | 3 | Open Listen. | `Xbox.OpenHomeSection {"id":"music"}` | — |
| See photos across camera and lens folders | ↓×3 → A (Photos timeline) | 4 | Open the photo timeline. | `Xbox.OpenHomeSection {"id":"pictures"}` | — |
| Open Add-ons when shown | ↓×4 → A | 5 | Open Add-ons. | `Xbox.OpenHomeSection {"id":"addons"}` | — |
| Open Favourites | ↓×4 → A, or ↓×5 → A with Add-ons shown | 5 or 6 | Show my favourites. | `Xbox.OpenHomeSection {"id":"favorites"}` | — |
| Open Weather when shown | ↓×5 → A, or ↓×6 → A with Add-ons shown | 6 or 7 | Open Weather. | `Xbox.OpenHomeSection {"id":"weather"}` | — |
| Open Settings | ↑ → Right (gear) → A | 3 | How do I open Settings? | `Input.Up` → `Input.Right` → `Input.Select` | — <br>Guide |
| Open the power menu | ↑ → A | 2 | Where is the power menu? | `Input.Up` → `Input.Select` | — <br>Guide |

These are reproducible forward paths. Hidden entries, a previously used top icon or a shorter wraparound route change the totals. With an empty video library, Watch offers movie artwork setup. With no indexed music, Listen opens files.

## Three views

The same gesture should answer the same question in every collection. Use a game collection, All videos, an album collection and the photo timeline for this check. Console pickers, menus and playback are separate screens.

| I want to… | Play · Watch · Listen · Photos | Presses | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|
| See details without losing my place | Wall → Y | 1 | How do I see details and keep my place? | — | — <br>Guide |
| Compare names in a List | Filmstrip → Y | 1 | How do I change Filmstrip to List? | — | — <br>Guide |
| Get back to the Wall | List → Y | 1 | How do I get back to the Wall? | — | — <br>Guide |
| Switch from Wall to List | Y → Y | 2 | How do I go from Wall to List? | — | — <br>Guide |
| Enlarge covers one size on Wall | RS right | 1 | How do I make covers bigger? | — | — <br>Guide |
| Shrink covers one size on Wall | RS left | 1 | How do I fit more games on screen? | — | — <br>Guide |

**Wall** shows the most artwork. **Filmstrip** keeps neighboring items visible below the details. **List** emphasizes names. Move with the D-pad or left stick. Release the right stick (RS) between sizes. Small → Medium → Large costs two tilts. During playback in Play, use View options → Cover size.

The left stick does what the D-pad does on every screen and repeats faster the further it is tilted. Photo zoom and screen calibration keep it for panning. Tilt the right stick up or down for volume. Left and right on the right stick seek during playback, resize walls, and in a sorted list jump to the previous or next letter, one letter per tilt. Clicking either stick does nothing outside games.

**Consistency check** — Highlight an item halfway through each collection. Press Y three times. The same item should still be selected. Check for a readable title, sharp artwork, sensible missing-art fallback and no size hint outside Wall. Record any delay separately from the three presses.

## Games

### Find a game

With the default controls and no active media, press **Start** in Wall, Filmstrip or List in an installed collection. The title search stays within the console and other active filters. Cancel to keep the old results, or submit an empty title to clear the title filter. During playback, use Filter. For the Left shortcut, start at the first column of the Wall.

| I want to… | Controller path | Presses | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|
| Search games by title | Start → type title → submit | 1 + typing | Which Turtles games do I own? | `Xbox.Games {"action":"search","query":"Turtles"}` | `games.search` |
| Jump near a known name | Left → Move to Jump to letter → A → Move to letter → A | 3 + moves | Which titles contain Turtles? | `Xbox.Games {"action":"filter_values","field":"title","query":"Turtles"}` | `games.filter_values` (suggestions) |
| Open the filter panel | Left → Move to Filter → A | 2 + moves | What can I filter my games by? | `Xbox.Games {"action":"filters"}` | `games.filters` |
| Open title search from Filter games | A (Title) → ↓×2 (Search) → A | 4 | Find Turtles on Super Nintendo. | `Xbox.Games {"action":"search","query":"Turtles","filters":{"platform":["Super Nintendo"]}}` | `games.search` |
| Apply a matching search from the keyboard | Type and submit → A (check highlighted match) → Move to OK → A → Move to Show games → A | 3 + typing + moves | Show the matching games on TV. | `Xbox.Games {"action":"show_results","query":"Turtles"}` | `games.show_results` |
| Filter by console, genre, year or availability | Filter games → Move to field → A → Move to value → A → Move to OK → A → Move to Show games → A | 4 + moves | Which Nintendo 64 games came out in 1998? | `Xbox.Games {"action":"search","filters":{"platform":["Nintendo 64"],"year":["1998"]}}` | `games.search` |
| Clear active filters | Filter games → Move to Reset → A → Move to Show games → A | 2 + moves | Clear the filters and show All games. | `Xbox.Games {"action":"show_results","filters":{}}` | `games.show_results` <br>TV |
| Launch the selected result | A → Resolve any version or save prompt | 1 + prompts | Launch the game I just picked. | `Xbox.Games {"action":"details","game_id":"$g"}` → `Xbox.Games {"action":"launch","game_id":"$g"}` | `games.details` → `games.launch` <br>Known ID |

**Worked example** — Home → A (Play) → A (All games) → Start → type Turtles and submit → A (first match). The final A is the launch decision. The keyboard counts as typing, including submit. If several games match, count the moves to the right one. A miss leaves the previous list intact. On the keyboard, B deletes one character. From OK, Down → A cancels. Home’s general search is separate.

**Phone shortcut** — From Play in the browser, tap Search → type a title → tap the title suggestion. For a platform or genre, tap its suggestion → Show on Xbox. Check the TV for the resulting selection before launching. [Browser controls](README.md#xbox-web-dashboard-and-chorus2-over-the-lan)

### Launch, resume and maintain games

| I want to… | Path from the selected game unless stated | Presses | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|
| Watch a gameplay preview | Pause on a supported game in Wall or List | 0 | Highlight that game so I can see its preview. | `Xbox.Games {"action":"focus","game_id":"$g"}` | `games.focus` <br>Related |
| Start a game with one version and no prompt | A | 1 | Start the installed game we picked. | `Xbox.Games {"action":"launch","game_id":"$g"}` | `games.launch` <br>Known ID |
| Choose an installed version | A → Move to version → A | 2 + moves + prompts | Start the version I chose. | `Xbox.Games {"action":"details","game_id":"$g"}` → `Xbox.Games {"action":"launch","game_id":"$g","version_index":"$v"}` | `games.details` → `games.launch` <br>Known ID |
| Use a different emulator | White → Move to Launch with → A → Move to emulator → A | 3 + moves + prompts | How do I use a different emulator? | `Input.ContextMenu` | — <br>Guide |
| Choose a saved state when offered | A → Move to saved slot → A | 2 + moves + prompts | Resume slot 2 on the version I chose. | `Xbox.Games {"action":"save_states","game_id":"$g","version_index":"$v"}` → only if direct → `Xbox.Games {"action":"launch","game_id":"$g","version_index":"$v","save_slot":2}` | `games.save_states` → `games.launch` |
| Start without resuming | A → Move to normal start → A | 2 + moves + prompts | How do I start without loading a state? | — | — <br>Guide |
| Inspect a native Xbox save | White → Move to Saved games → A → Move to slot → A | 3 + moves | Do I have a save for this Xbox game? | `Xbox.Games {"action":"save_states","game_id":"$g"}` | `games.save_states` (presence only) |
| Pin a game for later | White → Move to Add to favourites → A | 2 + moves | How do I pin this game? | `Input.ContextMenu` | — <br>Guide |
| Browse gameplay clips | Wall edge → Left → Move to Browse gameplay → A | 2 + moves | How can I browse gameplay clips? | — | — <br>Guide |
| Inspect missing artwork and clips | Wall edge → Left → Move to Audit game media → A | 2 + moves | Run a missing preview audit on the first page. | MCP `{"action":"assess"}` → `{"action":"start","activity":"game_previews","request_id":"$r","offset":0}` → `{"action":"status","job_id":"$j"}` | `setup.assess` → `setup.start` → `setup.status` <br>Clips only |
| Refresh local game metadata | Wall edge → Left → Move to Update library → A | 2 + moves | How do I refresh game metadata? | — | — <br>Guide |
| Check for game updates | Wall edge → Left → Move to Check for game updates → A | 2 + moves | How do I check for game updates? | `Xbox.HomeGames {"collection":"get"}` | — <br>Catalog only |
| Install and play homebrew | Get games → Move to game → A → Move to Install and play → A | 2 + moves + prompts | Help me install AssaultCube. | `Xbox.HomeGames {"collection":"get"}` → `Xbox.PlayHomeGame {"collection":"get","id":"$g"}` | — <br>TV choice |
| Install alongside a manual copy when offered | Get games → Move to game → White → Move to Install catalog version → A | 2 + moves + prompts | How do I keep my manual copy? | `Input.ContextMenu` | — <br>Guide |
| View saves left by removed games | Wall edge → Left → Move to Saved games → A | 2 + moves | Where are saves for deleted games? | — | — <br>Guide |

Launching an external title exits Kodi. A save badge means a save was found. Direct resume depends on the emulator. Follow its slot instructions when prompted. Native Xbox saves load inside the game. An install is complete when the verified game appears in All games. [Game setup and artwork](GAMES-ARTWORK.md) · [Wall sizes](tools/games-wall-timing/COVER-SIZES.md)

## Watch, Listen and Photos

| I want to… | Path | Presses | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|
| Play a movie | All videos → Move to movie → A | 1 + moves + prompts | Play Babygirl from 2024. | MCP `{"action":"search","query":"Babygirl"}` → check year → `{"action":"play_movie","movie_id":"$m"}` → `{"action":"now_playing"}` | `media.search` → `media.play_movie` → `media.now_playing` |
| Play an episode with a season picker | All videos → Move to show → A → Move to season → A → Move to episode → A | 3 + moves + prompts | How do I start an episode? | `Xbox.OpenHomeSection {"id":"movies"}` | — <br>Watch only |
| Play an episode when seasons are flattened | All videos → Move to show → A → Move to episode → A | 2 + moves + prompts | Where are the episodes if there is no season picker? | `Xbox.OpenHomeSection {"id":"movies"}` | — <br>Watch only |
| Read a description | Highlighted item on Wall → Y (Filmstrip) | 1 if metadata exists | What genre and year are listed for this game? | `Xbox.Games {"action":"details","game_id":"$g"}` | `games.details` <br>Attributes only |
| Resume a movie when asked | Resume prompt → Move to Resume → A | 1 + moves | Where do I resume from a bookmark? | — | — <br>Guide |
| Replace an incorrect poster | Video library options → Move to Change or remove a movie poster → A → Move to movie → A → Move to replacement → A | 3 + moves + prompts | How do I replace the wrong Babygirl poster? | — | — <br>Guide |
| See movie information | Playing movie → White | 1 | Show the movie information panel. | `Input.Info` | `media.now_playing` <br>Related |
| Inspect the player and codecs | Playing movie → Black | 1 | How do I see codec information? | — | — <br>Guide |
| Switch a subtitle track | Subtitle settings → Move to track selector → A → Move to track → A | 2 + moves | How do I change subtitle tracks? | `Input.ShowOSD` | — <br>Menu only |
| Get subtitles during playback | Subtitle settings → Move to Download subtitle → A → Move to result → A | 2 + moves + prompts | Where do I download subtitles? | `Input.ShowOSD` | — <br>Menu only |
| Open an album | Albums → Move to album → A | 1 + moves | List the tracks on Nothing But The Best. | `Xbox.HomeMusic {"folders":["albums","$a"]}`<br>MCP `{"action":"search_albums","query":"Nothing But The Best"}` → `{"action":"album_details","album_id":"$a"}` | `media.search_albums` → `media.album_details` |
| Play a track | Open album → Move to track → A | 1 + moves | Play the song I picked from that album. | MCP `{"action":"album_details","album_id":"$a"}` → `{"action":"play_track","album_id":"$a","track_id":"$t"}` | `media.album_details` → `media.play_track` → `media.now_playing` |
| Play a track starting at a music root with Albums visible | Listen root → Move to Albums → A → Move to album → A → Move to track → A | 3 + moves | Play the song I picked from that album. | MCP `{"action":"album_details","album_id":"$a"}` → `{"action":"play_track","album_id":"$a","track_id":"$t"}` | `media.album_details` → `media.play_track` → `media.now_playing` |
| View a photo full screen | Timeline → Move to photo → A | 1 + moves | How do I open this photo full screen? | `Input.Select` | — <br>Guide |
| Return to browsing | Full-screen photo → B | 1 | How do I return to my pictures? | `Input.Back` | — <br>Guide |
| See a photo from a different month | Timeline → Move to the month and photo → A | 1 + moves | How do I find last November’s photos? | `Xbox.HomePictures {"folders":[]}` | — <br>Folders only |

Check the title and year against the picture before accepting artwork. Skip uncertain results. Online subtitle search needs a configured provider. Photos should preserve chronological grouping without requiring a visit to each camera folder. See [media setup](README.md) for supported sources.

## Settings

**From the gear** — A opens Settings. The following counts start **inside Settings** on Games. Add **3** from Home. Each tile starts on its first category, with default unlocked controls and the relevant service available. Right enters the controls. Down changes category while still in the left column.

| I want to open… | Path from Games on the grid | From grid | From Home | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---:|---|---|---|
| Games | A | 1 | 4 | Where do I find Games settings? | `Input.Select` | — <br>Guide |
| Playback | Right → A | 2 | 5 | Where do I find Playback settings? | `Input.Right` → `Input.Select` | — <br>Guide |
| Library | Right×2 → A | 3 | 6 | Where do I find Library settings? | `Input.Right ×2` → `Input.Select` | — <br>Guide |
| Appearance | Right×3 → A | 4 | 7 | Where do I find Appearance settings? | `Input.Right ×3` → `Input.Select` | — <br>Guide |
| Connections | ↓ → A | 2 | 5 | Where do I find Connections settings? | `Input.Down` → `Input.Select` | — <br>Guide |
| Xbox | ↓ → Right → A | 3 | 6 | Where do I find Xbox settings? | `Input.Down` → `Input.Right` → `Input.Select` | — <br>Guide |
| Add-ons | ↓ → Right×2 → A | 4 | 7 | Where do I find Add-ons settings? | `Input.Down` → `Input.Right ×2` → `Input.Select` | — <br>Guide |
| Information | ↓ → Right×3 → A | 5 | 8 | Where do I find system information? | `Input.Down` → `Input.Right ×3` → `Input.Select` | — <br>Guide |
| Advanced | ↓×2 → A | 3 | 6 + unlock if required | Where do I find Advanced settings? | `Input.Down ×2` → `Input.Select` | — <br>Guide |

### Change a preference

| I want to… | Path from the named tile’s open page | Presses | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|
| Toggle game previews | Games → Right → A | 2 | How do I turn off autoplay? | Local `gamesgeneral.previews` | — <br>Guide |
| Toggle preview sound with previews enabled | Games → Right → ↓ → A | 3 | How can I mute just the previews? | Local `gamesgeneral.previewsound` | — <br>Guide |
| Choose a cover size | Games → Right → ↓×2 → A → Move to size → A | 5 + moves | Where can I set Large covers? | Local `dashboard.size` | — <br>Guide |
| Toggle saved-game prompts | Games → ↓ (Launching) → Right → A | 3 | How do I turn off save prompts? | Local `gamesgeneral.offersaves` | — <br>Guide |
| Read the controller guide | Games → ↓ → Right → ↓×2 → A | 5 | What are the game browsing controls? | Local `dashboard.guide` | — <br>Guide |
| Open video skip steps | Playback → Right → A | 2 | How do I adjust skip steps? | Local `videoplayer.seeksteps` | — <br>Guide |
| Choose a visualisation such as MilkDrop | Playback → ↓ (Music) → Right → A → Move to visualisation → A | 4 + moves | How do I turn on MilkDrop? | Local `musicplayer.visualisation` | — <br>Guide |
| Open slide timing | Playback → ↓×2 (Pictures) → Right → A | 4 | How do I slow down slideshows? | Local `slideshow.staytime` | — <br>Guide |
| Configure the Home menu | Appearance → Right → A (skin settings) → Move to section → A | 3 + moves | How do I hide Weather? | Local `lookandfeel.skinsettings` | — <br>Guide |
| Open temperature units | Appearance → ↓ (Regional) → Right → ↓×2 → A | 5 | Where do I change to Celsius? | Local `locale.temperatureunit` | — <br>Guide |
| Choose a screensaver | Appearance → ↓×2 → Right → A → Move to screensaver → A | 5 + moves | How do I pick a screensaver? | Local `screensaver.mode` | — <br>Guide |
| Preview the screensaver | Appearance → ↓×2 → Right → ↓×2 → A | 6 | How can I preview the screensaver? | Local `screensaver.preview` | — <br>Guide |
| Open Xbox system audio | Xbox → Right → A | 2 | Where is Xbox audio? | Local `system.xboxaudio` | — <br>Guide |
| Commit a whole-console audio change | Audio dialog → Move to option → A → Move to Review changes → A → Move to Save → A | 3 + moves + prompts | How do I set stereo for the whole Xbox? | Local `system.xboxaudio` | — <br>Guide |
| Open Kodi menu sound mode | Xbox → Right → ↓ → A | 3 | How do I change Kodi’s menu sounds? | Local `audiooutput.guisoundmode` | — <br>Guide |
| See temperatures, fan duty and owner | Xbox → ↓ (Cooling) | 1 | Who controls the fan and how hot is the Xbox? | MCP `{"action":"get_state"}` | `fan.get_state` |
| See connected controller ports | Xbox → ↓×2 (Controllers) | 2 | Which controller ports are in use? | MCP `{"action":"controllers"}` | `dashboard.controllers` |
| Inspect display output | Xbox → ↓×3 (Console) → Right → A | 5 | What resolution and refresh rate am I using? | MCP `{"action":"video_output"}` | `dashboard.video_output` |
| Inspect hardware | Xbox → ↓×3 → Right → ↓ → A | 6 | What board and SMC do I have? | MCP `{"action":"get_state"}` | `fan.get_state` <br>Partial |
| Inspect storage | Xbox → ↓×3 → Right → ↓×2 → A | 7 | How much space is left on each drive? | MCP `{"action":"storage"}` | `dashboard.storage` |
| Inspect network status | Xbox → ↓×3 → Right → ↓×3 → A | 8 | Are my remote services ready? | MCP `{"action":"get_state"}` | `remote_access.get_state` <br>Services only |
| Browse system information | Information → Move to a category | moves only | How long has Kodi been running? | `Xbox.GetDashboardStatus` | `dashboard.status` |
| Toggle debug logging | Advanced → Right → A | 2 | Where do I enable debug logging? | Local `debug.showloginfo` | — <br>Guide |
| Open profiles | Advanced → ↓×2 → Right → A | 4 | How do I switch profiles? | Local `dashboard.profiles` | — <br>Guide |

**Example** — Check controller ports from Home in **8** presses. ↑ → Right → A (Settings) → ↓ → Right → A (Xbox) → ↓×2 (Controllers). No additional confirmation is needed to read the status.

### Set up and repair the library

| I want to… | Path from the open Library page | Presses | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|
| Open video sources | Right → A | 2 | How do I add a video folder? | Local `source.videos` | — <br>Guide |
| Open music sources | Right → ↓ → A | 3 | How do I add a music folder? | Local `source.music` | — <br>Guide |
| Open photo sources | Right → ↓×2 → A | 4 | How do I add a photo folder? | Local `source.pictures` | — <br>Guide |
| Request a video scan | ↓ (Updates) → Right → A | 3 | Scan my video sources. | MCP `{"action":"start","activity":"scan_video","request_id":"$r"}` → `{"action":"status","job_id":"$j"}` | `setup.assess` → `setup.start` → `setup.status` |
| Request a music scan | ↓ → Right → ↓ → A | 4 | Scan my music sources. | MCP `{"action":"start","activity":"scan_music","request_id":"$r"}` → `{"action":"status","job_id":"$j"}` | `setup.assess` → `setup.start` → `setup.status` |
| Start finding movie artwork | ↓×2 (Artwork) → Right → A | 4 | Find missing movie posters. | MCP `{"action":"assess"}` → `{"action":"start","activity":"movie_posters","request_id":"$r"}` → `{"action":"status","job_id":"$j"}` | `setup.assess` → `setup.start` → `setup.status` <br>TV job |
| Start finding TV artwork | ↓×2 → Right → ↓ → A | 5 | Fill missing TV posters and episode summaries. | MCP `{"action":"start","activity":"tv_art","request_id":"$r"}` → `{"action":"status","job_id":"$j"}` | `setup.assess` → `setup.start` → `setup.status` |
| Start finding album artwork | ↓×2 → Right → ↓×2 → A | 6 | Fill in missing album covers. | MCP `{"action":"assess"}` → `{"action":"start","activity":"album_art","request_id":"$r"}` → `{"action":"status","job_id":"$j"}` | `setup.assess` → `setup.start` → `setup.status` <br>TV job |
| Open File manager | ↓×3 (Files) → Right → A | 5 | Where is File manager? | Local `dashboard.files` | — <br>Guide |
| Check free space | ↓×3 → Right → ↓ → A | 6 | Which drive has the most free space? | MCP `{"action":"storage"}` | `dashboard.storage` |

Start with Sources when content is missing. Scan only the libraries you use. When a scan finishes, find a known item, check its image and read its summary. A queued request alone proves none of those outcomes.

## Connections

Start inside Connections on **Web remote**. Add **5** from Home. These paths assume a build with Tailscale and ngrok and a configured web remote. Pairing, authentication and phone actions are separate.

| I want to… | Path | Presses | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|
| See the local browser address or QR | Web remote | 0 | How do I open the remote on Wi-Fi? | Local `services.webserver` | — <br>Guide |
| Check FTP status | ↓ (FTP server) | 1 | Is FTP listening? How many uploads are running? | `Xbox.GetDashboardStatus` | `dashboard.status` |
| Open FTP connection details | ↓ → Right → ↓ → A | 4 | Where do I find the FTP address and username? | Local `services.ftpdetails` | — <br>Guide |
| See the connected Tailscale browser QR | ↓×2 (Tailscale) | 2 | Give me the Tailscale link for my browser. | MCP `{"action":"get_state"}` | `remote_access.get_state` <br>Use tailscale.browser_url |
| Start first-time Tailscale approval | ↓×2 → Right → A | 4 + prompts | Help me pair Tailscale for the first time. | MCP `{"action":"get_state"}` → `{"action":"begin_setup","provider":"tailscale"}` → `{"action":"setup_status","setup_id":"$s"}` | `remote_access.get_state` → `remote_access.begin_setup` → `remote_access.setup_status` <br>TV + phone |
| Check personal agent status | ↓×3 (Personal agents) | 3 | Where do I check whether agents are enabled? | Local `services.mcp` | — <br>Guide |
| Show the agent address with MCP enabled | ↓×3 → Right → ↓ → A | 6 | What is my Tailscale MCP address? | MCP `{"action":"get_state"}` | `remote_access.get_state` <br>Use tailscale.mcp_url |
| See ngrok status | ↓×4 (Public access) | 4 | Is ngrok accepting requests? | MCP `{"action":"get_state"}` | `remote_access.get_state` |
| Show first-time ngrok setup code | ↓×4 → Right → A | 6 + prompts | Help me pair ngrok for the first time. | MCP `{"action":"get_state"}` → `{"action":"begin_setup","provider":"ngrok"}` → `{"action":"setup_status","setup_id":"$s"}` | `remote_access.get_state` → `remote_access.begin_setup` → `remote_access.setup_status` <br>TV + phone |
| Open network details | ↓×5 (Local network) → Right → A | 7 | How do I see local network details? | Local `dashboard.network` | — <br>Guide |

For a phone remote, scan the **browser** QR and sign in. The address ends in **/**. The **/mcp** address is for agents. An already paired Xbox should skip setup. Verify the intended route from another device before calling it usable. Leave Web remote enabled when relying on Tailscale or public access.

## Add-ons

Start at the **Xbox add-ons list**. From Settings, open Add-ons → Move to Xbox add-ons → A. Each row counts through opening the tool. The final column names the outcome to verify, since the remaining choices depend on the device, source and account.

| I want to… | Path | Presses | Check before calling it done | Personal agent phrase | Technical query | MCP tool |
|---|---|---:|---|---|---|---|
| Audit apps and emulators | Move to Xbins → A | 1 + moves | Known older, uncertain, missing and matching builds | Which apps and emulators can I upgrade? | Local catalog and installed launchers | `xbins.audit` → `xbins.status` |
| Upgrade verified builds | Xbins → Upgrade all → A → Down → A | 2 + moves + Down | Verified replacements and backups | Apply the reviewed plan. | Confirm the fresh upgrade plan | `xbins.upgrade_all` → `xbins.status` → audit |
| Restore backups | Xbins → Restore backups → A → Down → A | 2 + moves + Down | Previous launchers verified | Restore the listed backups. | Confirm the fresh rollback plan | `xbins.rollback` → `xbins.status` → audit |
| Install a game | Move to Get games → A | 1 + moves | Installed badge and successful launch | What is in Get games? | `Xbox.HomeGames {"collection":"get"}` | — <br>Catalog only |
| Fill missing game media | Move to Find game artwork and previews → A | 1 + moves | Matched cover or playable clip on the wall | Run a missing preview audit on the first page. | MCP `{"action":"assess"}` → `{"action":"start","activity":"game_previews","request_id":"$r","offset":0}` → `{"action":"status","job_id":"$j"}` | `setup.assess` → `setup.start` → `setup.status` <br>Clips only |
| Remap a Kodi button | Move to Controller shortcuts → A | 1 + moves | Saved mapping works on the chosen screen and Back still works | How do I remap a button? | — | — <br>Guide |
| Stream a station | Move to Internet radio → A | 1 + moves | Hear the selected stream | How do I listen to internet radio? | — | — <br>Guide |
| Browse a server | Move to Jellyfin → A | 1 + moves | Authorize Quick Connect and play a compatible file | How do I connect Jellyfin? | — | — <br>Guide |
| Install a disc backup | Move to Install Xbox disc image → A | 1 + moves | Check space and destination before confirming | Where do I install my disc backup? | — | — <br>Guide |
| Protect game progress | Move to Save backups → A | 1 + moves | Verify the backup before any shared save is restored | How do I back up my saves? | — | — <br>Guide |
| Set up subtitles | Move to OpenSubtitles → A | 1 + moves | A matching track displays during playback | How do I set up subtitle downloads? | — | — <br>Guide |
| Choose a city | Move to Weather → A | 1 + moves | City and forecast match | How do I choose a weather city? | — | — <br>Guide |
| Try a palette or preset | Move to Themes and visualizations → A | 1 + moves | Preview the selection and confirm or revert | How do I try a new palette? | — | — <br>Guide |
| Inspect requirements | Highlighted add-on → White | 1 | Source and requirements are visible | Where can I see this add-on’s requirements? | — | — <br>Guide |

[Add-on prerequisites and hardware results](ADDON-PARITY.md)

## Phone and personal agents

These journeys move input off the controller. Start in an authenticated browser or paired agent. Count a submitted message as one request. Record any extra confirmation separately.

| I want to… | Path | Input | Check | Personal agent phrase | Technical query | MCP tool |
|---|---|---|---|---|---|---|
| Replay a recent game from the phone | Web Play → tap recent cover | 1 tap + prompts | The selected game takes over the TV | Play my most recent game. | `Xbox.HomeGames {"collection":"recent"}` → `Xbox.PlayHomeGame {"collection":"recent","id":"$g"}`<br>MCP `{"action":"search","sort":"last_played","limit":1}` → `{"action":"details","game_id":"$g"}` → `{"action":"launch","game_id":"$g"}` | `games.search` → `games.details` → `games.launch` <br>Check history |
| Play a song from the phone | Web Listen → Albums → album → track | 3 taps from Listen | Hear the selected track | Play the song I picked from that album. | MCP `{"action":"album_details","album_id":"$a"}` → `{"action":"play_track","album_id":"$a","track_id":"$t"}` | `media.album_details` → `media.play_track` → `media.now_playing` |
| Find a game without interrupting anyone | Ask the agent | 1 request | Results include titles and IDs. The TV stays put. | Which Turtles games do I have? | `Xbox.Games {"action":"search","query":"Turtles"}` | `games.search` |
| Assess setup | Ask the agent | 1 request | Recommendations reflect actual libraries and start no jobs | What is missing from my library? | MCP `{"action":"assess"}` | `setup.assess` |
| Diagnose heat | Ask the agent | 1 request | Read owner, target and history before suggesting changes | Why is the fan low? Check the trend. | MCP `{"action":"get_state"}` → `{"minutes":15}` | `fan.get_state` → `thermals_history` |
| Get a usable remote link | Ask the agent | 1 request | The response points to the web remote | Give me the Tailscale link to control the Xbox in a browser. | MCP `{"action":"get_state"}` | `remote_access.get_state` <br>Use tailscale.browser_url |
| Identify controllers | Ask the agent | 1 request | Report connected ports or say when unavailable | Which ports have controllers? | MCP `{"action":"controllers"}` | `dashboard.controllers` |

### More things an agent can do

| Journey | Personal agent phrase | Technical query | MCP tool |
|---|---|---|---|
| Read the screen | What’s on my Xbox screen? | MCP `{}` | `screenshot` |
| Discover recent movies | Which movies did I add recently? | `VideoLibrary.GetRecentlyAddedMovies` | `media.recent` |
| Play a whole album | Play the Sinatra album we found. | MCP `{"action":"play_album","album_id":42}` with the returned numeric ID | `media.play_album` |
| Check playback | How much time is left? | MCP `{"action":"now_playing"}` | `media.now_playing` |
| Pause playback | Pause what’s playing. | MCP `{"action":"pause"}` | `media.pause` |
| Continue playback | Resume the paused player. | MCP `{"action":"resume"}` | `media.resume` |
| Check cooling | Who controls my fan? | MCP `{"action":"thermals"}` | `dashboard.thermals` |
| Set a curve | Set a 58°C target with a 24% minimum. | MCP `{"action":"set_curve","target_temp_c":58,"min_percent":24}` | `fan.set_curve` |
| Set a temporary speed | Set the fan to 60% for 10 minutes. | MCP `{"action":"set_manual","percent":60,"ttl_minutes":10}` | `fan.set_manual` |
| Restore firmware control | Hand the fan back to the Xbox. | MCP `{"action":"set_smc_auto"}` | `fan.set_smc_auto` |

Ask for a screenshot only when appropriate. It can include private on-screen information. Read cooling state and trends before recommending changes. Only change fan control on an explicit request and verify with fresh samples. [Cooling skill](skills/xbox-cooling/SKILL.md)

### Where the agent needs to stop

- **Games** — Ignore null last-played values. If history is empty, say so. Read details for version choices. A version index selects an installed variant, not a save slot. A focused cover needs an active results wall. Focus cannot guarantee a clip exists. Launch exits Kodi and a queued reply does not prove the game started.
- **Movies and music** — Resolve the movie year and ID or album and track ID. Use media.now_playing to check the actual title. A queued reply is only an acknowledgement. A paused player and a saved bookmark are different.
- **Remote control** — Give the user tailscale.browser_url for their phone and mcp_url for their connector. A null browser URL means no ready web route. Keep the legacy endpoint field for existing connectors. Verify the same instance_id from a second authenticated connection before reporting reachability.
- **Library** — TV jobs count shows with missing posters or plots. A scan counts configured sources. Only scan when asked. A scan_ended state means the queue is idle. Verify a known item before claiming success. A scan_requested state means completion could not be established.

### What changed

| Journey | Before | Now | Remaining check |
|---|---|---|---|
| Title search | 12 fixed presses plus variable inputs and two agent lookups | 4 fixed presses plus variable inputs and one agent lookup | Try no matches and a console filter. |
| Phone remote | Parse an agent endpoint | Read browser_url or mcp_url | Open the link from a second device. |
| Media | Search movies or play a whole album | Play a movie or individual track by ID | Confirm the title and playback progress. |
| Setup | Three maintenance activities | TV artwork plus music and video scans bring the total to six | Verify library changes after the queue clears. |
| Saves | Version selection only | Ask for slots and direct capability per version | Confirm actual game progress after handoff. |

## Review

The next friction to measure is **recovery**. Try a misspelled game, two films with the same name, an empty library and an unsupported save slot. Check whether the next step is obvious and whether backing out preserves the previous selection.

### Verification so far

The XODK 0.1.14 test build passed kernel import checks. The packaged skill text matched all four source files. Ten host checks passed across journeys, Settings and emulator selection. The synthetic C++ save tests covered direct SNES slots, latest-only rules and guided emulators. A scripted client fixture issued one games.search for Turtles. This checks client routing with a simulated model response.

### Agent results on hardware

These were authenticated MCP requests to the physical console. Voice interpretation in Muse was outside this run.

| Journey | Evidence |
|---|---|
| Title search | One `games.search` query for Turtles returned 14 matches without changing the TV. |
| Web remote | The Tailscale browser link matched the QR and was separate from the agent URL. Tailscale reported connected and ngrok accepted HTTPS. The Windows client denied HTTP with socket error 10013 and Tailscale ping timed out. End-to-end browser access remains unverified. |
| Movie and song | Babygirl (2024) advanced from 2.45 to 8.87 seconds. Sinatra track 2 advanced from 2.22 to 14.04 seconds. An invalid track ID was rejected and playback remained idle. |
| Maintenance | A music scan went from queued to running to scan_ended. The Sinatra album remained searchable. With zero video sources the scan was skipped. TV assessment initially counted an empty Specials row. After the fix South Park reported complete and the job skipped. Both season posters and all three episode plots were present in the database. No new artwork download or populated video scan was demonstrated. |
| Saves | The SNES Rev 1 copy reported two direct slots. MCP launched slot 1 at Cranky’s Cabin on the Reptile Rumble map, matching its previous capture. The controller loaded slot 2 at Funky’s Flights. These were distinct from the normal intro. Slot 99 and a guided SM64 slot were rejected without launching. Halo 2 reported an in-game save. |

### Controller review sheet

Use the same build and profile. Try once from fresh focus and once after returning. Enter actual presses including movement, then note time until usable. A slow two-press route still deserves attention.

| Journey | Reference | Fresh | Return | Time to usable | Where did I hesitate? |
|---|---:|---|---|---|---|
| Home → replay first recent, no prompts | 2 | — | — | — | — |
| Home → All games | 2 | 2 | — | — | A separate run stopped on Platforms |
| Home → All games → submit don | 3 + typing | 24 | — | — | 21 keyboard presses |
| Home → SNES → don → fifth game | 4 + typing + moves + launch | 30 | — | — | Intro appeared |
| Watch wall → Babygirl | 1 + moves | 3 | — | — | From South Park |
| Listen root → Sinatra track 2 | 3 + moves | 8 | — | — | Parent rows cost a press each |
| Library → Find TV artwork | 5 | 5 | — | — | No additions needed |
| SNES Rev 1 → inspect slots | 4 | 4 | — | — | Two slots visible |
| Play → cycle three views | 3 | — | — | — | — |
| Watch → cycle three views | 3 | — | — | — | — |
| Listen → cycle three views | 3 | — | — | — | — |
| Photos → cycle three views | 3 | — | — | — | — |
| Home → Photos timeline | 4 | — | — | — | — |
| Home → toggle preview sound | 7 | — | — | — | — |
| Home → connected Tailscale QR | 7 | 7 | — | — | Matched browser URL |
| Home → controller ports | 8 | — | — | — | — |

### Where the routes come from

[RPC and MCP dispatch](xodk/application/web/rpc.cpp) · [Library jobs](xodk/application/web/LibraryActions.inc) · [Remote handoff](xodk/application/web/RemoteAccess.inc) · [Browser client](port/addons/webinterface.default/dashboard.js)

[Home menu](port/addons/skin.estuary/xml/Home.xml) · [Games menu](port/addons/skin.estuary/xml/MyPrograms.xml) · [Filter and launch logic](port/xbmc/programs/GUIWindowPrograms.cpp) · [All videos](port/addons/skin.estuary/xml/Custom_1111_AllVideos.xml) · [Settings grid](port/addons/skin.estuary/xml/Settings.xml) · [Category order and actions](xodk/application/web/ChorusSettings.cpp) · [Project design principles](../README.md#design-principles)
