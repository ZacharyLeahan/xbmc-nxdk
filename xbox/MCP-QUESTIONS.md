# Questions to ask the Xbox

Physical Xbox, authenticated public MCP endpoint. The existing build answered 30 of 42 questions. The updated build answered 34. Both runs discovered the same two tools, `dashboard` and `games`.

Each question was mapped to MCP calls and checked against the returned fields or library results. Questions that share a status field used the same snapshot. For the five action requests at the end, the check inspected advertised actions. This measures what an agent can answer with MCP. Natural-language routing in individual agent apps needs a separate test.

## Installed tool upgrades

| Tool | Action | Result |
| --- | --- | --- |
| dashboard / fan | thermals / get_state | Live temperatures, actual duty, ownership, stored settings, override expiry, last change, hardware identity, uptime and playback. |
| fan | set_curve, set_manual, set_smc_auto | Select the Kodi curve, a timed manual override or firmware control. |
| thermals_history | minutes | Four hours of 15-second samples in RAM. Statistics cover all available readings even when the returned series is downsampled. |
| dashboard | controllers | Lists the Xbox input devices detected on physical ports 1–4, their reported types, the controller count, and any device whose port could not be determined. An empty device list means no XID device was detected on that port. |
| dashboard | storage | Mounted user-visible hard disk volumes with free and total bytes. |
| dashboard | video_output | GUI width and height, output timing and detected AV pack. |
| media | search, recent | Movie IDs and titles, paged with offset and limit. Search takes a title substring. |
| media | now_playing, pause, resume | Playback state, title and elapsed, duration and remaining seconds. Idle players return an explicit idle state. |
| games | details, launch | Use the game ID from search and the version index from details. Multiple versions require an explicit choice. Launch returns queued before Kodi hands the console to the game. |

On December 13 the physical Xbox served the new temperature, storage, display and movie responses over its authenticated ngrok endpoint. Two pause requests held the same playback position in *Parasite*. Resume advanced the clock. A request for the second installed version of *Snowboard Kids 2* queued the launch and the game appeared on the TV.

On the physical 128 MiB Xbox, the public MCP endpoint reported four Controller S devices. During a six-second USB disconnect of the port 4 receiver, it reported three controllers and an empty port 4. Ports 1–3 retained their original entries. The four-device result returned after the receiver reattached.

### Cooling acceptance on the physical 128 MiB Xbox

XODK 0.1.11, December 13. On the deployed build, firmware owned the fan at idle (60 C CPU, 52 C board, 40% duty). An authenticated ngrok call set the Kodi target to 58 C with a 24% minimum. History recorded 44% duty 13 seconds later and 54% at 28 seconds. This verifies a ramp within a minute. Equilibrium was not measured.

A one-minute manual override at 56% expired back to the 58 C curve. Out-of-range inputs clamped to 40/68 C and 20/100%, and the default manual TTL was 3,600 seconds. Exiting Kodi with a fresh 54% override restored the original configuration before returning to the dashboard. Relaunch showed SMC ownership. A separate startup test recovered an outstanding override from the saved profile. Toggling the on-TV fan override produced kodi_manual at 40% while the remote override reported server_manual. Both thermal snapshot entry points also identified a playing movie. The console was returned to firmware control.

## Earlier test findings

- **Dashboard status.** Add the active window name and total and available physical RAM. Clients can calculate used RAM. The retest checked the installed memory against the hardware configuration and verified the available reading was within its bounds.
- **Games.** Search, filter refinement, details and history already cover the read-only questions. Put launch under `games.launch` so the same game ID can carry through from search. It needs its own launch-and-return test.
- **Screenshots.** The follow-up hardware test called the new `screenshot` tool with empty arguments over LAN and authenticated ngrok. Both returned a 720Ã—480 JPEG of the current Kodi screen in an MCP image content block.
- **Media.** Movie search, now playing and playback control would share one `media` tool. Test it with a known movie playing so its title, pause state and resume can be checked independently.
- **Temperature and disk capacity.** Consider more read-only dashboard fields after validating the temperature sensor and per-drive free space. Neither needs a separate tool.
- **Restart.** If exposed, make it an explicit dashboard action. Its integration test should verify that the Xbox restarts and the client reconnects.

## Question-by-question results

| Question | MCP route | First run | Retest |
| --- | --- | --- |
| How long has Kodi been running? | dashboard.status | Answered | Answered |
| How long since the Xbox kernel started? | dashboard.status | Answered | Answered |
| Which Kodi version is running? | dashboard.status | Answered | Answered |
| What is the volume level? | dashboard.status | Answered | Answered |
| Is the sound muted? | dashboard.status | Answered | Answered |
| Is an audio or video player active? | dashboard.status | Answered | Answered |
| What is the active window ID? | dashboard.status | Answered | Answered |
| Can FTP accept connections? | dashboard.status | Answered | Answered |
| How many FTP clients are connected? | dashboard.status | Answered | Answered |
| Are any uploads in progress? | dashboard.status | Answered | Answered |
| Are any downloads in progress? | dashboard.status | Answered | Answered |
| What is the active screen called? | dashboard.status | Gap | Answered |
| How much physical RAM does the console have? | dashboard.status | Gap | Answered |
| How much physical RAM is available now? | dashboard.status | Gap | Answered |
| What is the CPU temperature? | dashboard.status | Gap | Gap |
| How much free disk space is left on F? | dashboard.status | Gap | Gap |
| What is the current movie title? | dashboard.status | Gap | Gap |
| How much physical RAM is currently in use? | dashboard.status (calculated) | Gap | Answered |
| Is FTP connected but idle? | dashboard.status (calculated) | Answered | Answered |
| Which game attributes can I filter on? | games.filters | Answered | Answered |
| Which genres can I browse? | games.filter_values | Answered | Answered |
| Which platforms can I browse? | games.filter_values | Answered | Answered |
| Which publishers can I browse? | games.filter_values | Answered | Answered |
| Which developers can I browse? | games.filter_values | Answered | Answered |
| Which release years can I browse? | games.filter_values | Answered | Answered |
| Which game features can I browse? | games.filter_values | Answered | Answered |
| Which installation types can I browse? | games.filter_values | Answered | Answered |
| Do I have games from a particular publisher? | games.search | Answered | Answered |
| Does the predicted publisher count match the search? | games.filter_values + search | Answered | Answered |
| Which versions of this game are installed? | games.details | Answered | Answered |
| How many recorded launches does this game have? | games.details | Answered | Answered |
| When was it last played, if recorded? | games.details | Answered | Answered |
| What metadata is available for this game? | games.details | Answered | Answered |
| Which games have I launched most often? | games.search | Answered | Answered |
| Which games did I play most recently? | games.search | Answered | Answered |
| Can I find games with missing publisher information? | games.search | Answered | Answered |
| Can I narrow a publisher search by genre? | games.filter_values + search | Answered | Answered |
| Can you show me a screenshot? | `screenshot` | Gap | Verified in follow-up |
| Can you launch the selected game? | MCP discovery only | Gap | Gap |
| Which movies match this title? | MCP discovery only | Gap | Gap |
| Can you pause playback? | MCP discovery only | Gap | Gap |
| Can you restart the console? | MCP discovery only | Gap | Gap |
