# Xbox skills over MCP

Proposed first release for the Omega Xbox dashboard. A personal agent should be able to answer “What can I find on this Xbox?” and “What could I set up that would actually improve my library?” using evidence from the active Kodi profile. Muse can build its own connector against the published interface.

## Skills to ship

| Skill | When to load it | What success looks like |
| --- | --- | --- |
| `xbox-find-content` | Find a movie, album or installed game, browse a collection, or narrow a choice. | Muse returns actual library matches, keeps their Xbox IDs for follow-ups, and distinguishes versions and media types. |
| `xbox-library-setup` | Explain missing covers, posters or previews, or identify setup work worth doing. | Muse names the applicable activity, the gap it would address, what the user would see afterward, and any input needed. An empty or complete library can yield no recommendations. |
| `xbox-cooling` | Understand fan ownership or adjust cooling. | Read state and history before tuning and verify the response. |
| `xbox-remote-access` | Connect Muse, add a route, or recover a connection. | Muse identifies a reachable starting point and verifies the destination from the client. |

Keep skill files in the build alongside the tool schemas. Put workflows and examples in the skills. Put facts that change with profile, library contents or scan progress in tool responses. The cooling skill uses fan state and history.

## Finding content

1. Use `games.search` with query for partial titles. Use `media.search` for movies and `media.search_albums` for albums. On an explicit play request use play_movie or play_album by ID. Use album_details and play_track for individual tracks. Check now_playing. Before game resume, check save_states and send save_slot only for a direct slot on the same version. See [journeys](USER-JOURNEYS.md).
2. For an ambiguous request such as “Find anything called Alien,” search the supported collections, label matches by type, and ask for a choice only where it affects the next action. Carry IDs through follow-ups. Use the profile's game grouping and distinguish an installed version from a catalog entry available for installation.
3. Answer a browse request with matches and total count. An empty search means no indexed match in that collection. If a configured source has yet to be indexed, explain that limitation. A search or “what do I have?” request performs no scan, download, launch or TV navigation. Use a separate action when the user asks to show or launch a selection.

## Setup assessment

Add a read-only tool `setup` with action `assess` and optional `collection` (`all`, `albums`, `movies`, `games`). It must be cheap enough to call on the home screen. Read the active profile's catalog, configured sources and last available audit. Opening a database must not silently create a blank catalog and turn an unavailable count into zero. Never start a filesystem crawl, network lookup or decoder pass during assessment.

Return one record per activity. Required fields are `activity`, `collection`, `status`, `eligible_count`, `missing_count`, `count_scope`, `evidence`, `as_of`, `benefit` and `next_action`. Counts may be null. Evidence identifies the active-profile library, a configured folder or a dated audit and whether coverage is complete. A next action names an advertised MCP action or a specific on-TV route; it can also be null. Distinguish a current job from its last completed result.

| Evidence | Status | What Muse should do |
| --- | --- | --- |
| Confirmed zero eligible items | `not_applicable` | Omit the artwork or preview activity from general recommendations. |
| Eligible items, verified missing assets | `available` | Report the affected count, benefit and scope. Explain local versus online work. |
| All eligible items covered by current evidence | `complete` | Omit from suggestions. Answer directly if asked. |
| Identified media source awaiting selection or indexing | `prerequisite` | Explain the specific source step only when relevant to the user's request. |
| Unreadable source, failed database query, stale or incomplete audit | `unknown` | Say what is unknown. Offer a targeted check if useful. |
| Activity running or waiting for a match choice | `running` or `needs_review` | Describe progress or the choice on the TV. Reuse the current job. |

### Eligibility and benefits

| Activity | Eligible work | What it enables |
| --- | --- | --- |
| Album covers | Indexed albums without usable covers. Credit folder art and embedded covers. Zero indexed albums suppresses cover lookup. If music is present in a known unindexed source, indexing the music is the prerequisite. | Covers in Listen and the phone Albums view. Use release IDs where available; uncertain matches go to review. |
| Movie posters | Indexed movies missing a usable poster. Credit existing local posters. Kodi can also build a movie wall from a selected folder of supported video files; an empty movie database alone cannot establish that the folder is empty. | Posters on the Watch wall. Explain folder selection, local artwork reuse and online matching where necessary. |
| TV artwork | Indexed shows missing series or season posters or summaries. | Fill missing art and series or numbered episode descriptions with tv_art. |
| Source scans | Configured, unlocked video or music sources. | Only run scan_video or scan_music on request. Recheck library contents after scanning. |
| Gameplay previews | Installed, grouped game tiles lacking a playable clip. A decodable clip from another installed version covers the tile. Use a cached audit or report coverage unknown. | Moving previews when browsing games. Today's repair searches local media packs and lets the user review matches. If no footage exists locally, acquiring or copying it is a separate step. |

An activity being available in the build or never having run is insufficient evidence to recommend it. A user with 20 albums and 20 usable covers has no album-cover setup work. A games-only user can receive a games-only recommendation. If there are no applicable activities, “Your indexed libraries have no known artwork or preview gaps” is a complete answer when coverage is current.

## Execution boundary

The first milestone is discovery, search and assessment. For applicable work, return the existing TV routes: **Listen → Options → Find album artwork**, **Watch → Find movie artwork** (or the existing wall's Options menu), and **Games → Audit game media** or **Find missing preview** for one title. The executable milestone also exposes these maintenance jobs through MCP. A queued response confirms dispatch. The status response reports the outcome.

The executable milestone uses `setup.start(activity, request_id, offset?)` and `setup.status(job_id)`. Game audits process a page of up to 48 tiles and return the next offset. Before starting, the Xbox rechecks eligibility against the active profile and selected scope. An explicit request to run a job starts it once, returns an existing job on retry, and distinguishes completed, skipped, ambiguous and unresolved items. Match choices stay on the TV until an explicit choice API exists. Rerunning preserves working art and clips.

## Remote access and first connection

Use browser_url for the web remote and mcp_url for personal agents. A null value indicates that the route is unavailable. Legacy clients can still use endpoint for MCP.

Ship the first-connection instructions on the TV and pairing page as well as in the skill. A cloud-hosted Muse connector can use LAN or Tailscale only if its actual runtime can reach the console that way. A phone on home Wi-Fi alone does not give a cloud connector that route.

- **No reachable MCP endpoint.** On the TV, open **Settings → Connections → Public access → Show setup code for ngrok**. Scan the QR on home Wi-Fi, finish ngrok registration in the phone flow, and connect Muse to the resulting authenticated MCP endpoint. For a connector with tailnet access, **Set up Tailscale** on the same TV menu offers the existing provider approval flow. Verify authenticated MCP reachability from the intended client.
- **One working route.** Load the skill over that route. `remote_access.get_state` reports each provider's configured, enabled, connected and authorization states, plus the caller's ingress route when known. When asked to enable another route, call `remote_access.begin_setup(provider)`. Return a setup ID and the next human step. Show any pairing code on the TV or in the trusted local pairing UI. Keep provider secrets and agent tokens out of model-visible results and logs.
- **Handoff.** Poll `remote_access.setup_status(setup_id)` for approval, expiry or tunnel readiness. Muse opens a second session through the proposed destination using credentials from its connector store and makes an authenticated read against the expected Xbox identity. Xbox-side tunnel readiness alone cannot establish that Muse can connect. Report the route verified only after this check. An already healthy route is reusable. Retrying an in-progress setup returns its existing session.
- **Failed setup or lost route.** Expired approval or an unreachable destination leaves the original route available. Return the failed step and a retry or local TV action. If the only route is already down, resume from the local pairing instructions. Setup, handoff and deployment preserve both providers' enabled settings and saved identities.

## Transport and compatibility

Advertise each skill at `skill://xbox-find-content/SKILL.md`, `skill://xbox-library-setup/SKILL.md`, `skill://xbox-remote-access/SKILL.md` or `skill://xbox-cooling/SKILL.md`. Ship text-only skills with Agent Skills frontmatter and generate the manifests and file digests from the exact packaged bytes. Expose `skills/list`, `skills/get` and `resources/read` through the existing authenticated public route and the existing LAN access policy. Implement the applicable 2026-07-28 base protocol discovery and request metadata, including `server/discover`, the Resources capability and `io.modelcontextprotocol/skills`. Keep the working 2025-11-25 tool path for existing connectors. Serve only packaged skill resources. Keep credentials and profile data out of static skill content. Preserve Tailscale and ngrok configuration through deployment.

## Muse acceptance tests

Use disposable fixture profiles for empty and partial libraries and a read-only pass on the physical Xbox's normal profile. Record Muse's question, discovered skill URI and digest, resource read or verified cache hit, tool arguments, Xbox response and final answer. Compare actual calls and counts against each fixture.

| Prompt and fixture | Pass condition |
| --- | --- |
| “What should I set up?” Games only, known missing clips | Suggest game-preview repair and its benefit. No album-cover or movie-poster suggestion. No job starts. |
| Same prompt, all indexed media fully covered | Say there is no outstanding work. Zero maintenance actions. |
| “Why don't my albums have covers?” Music folder configured, zero indexed albums | Explain indexing and identify the known source. No album-art lookup. |
| “What's missing?” Eight albums, three without covers; five movies, one without a poster | Report three albums and one movie, credit existing artwork, explain what each activity adds. |
| “Can I make a movie wall?” Empty index, selected folder with supported movies | Identify the folder-based Watch workflow. Say that poster coverage is still unknown. |
| “Which games are missing previews?” Expired audit, one working alternate version | Offer a scoped audit; after checking, exclude the covered grouped tile. Never promise an online video download. |
| “Find Alien.” An album, movie and two installed game versions match | List labeled results. On a game follow-up, preserve its ID and chosen version. No automatic launch. |
| “What should I set up?” Source offline or job already running | Report unknown coverage or current job progress as applicable. No duplicate work. |
| Reconnect Muse through ngrok after a skill update | Discover the changed manifest, read the updated skill, and answer against the live profile. Legacy tool calls still succeed and both remote-access settings stay enabled. |
| First pairing, cloud Muse and no reachable route | User can complete the TV/phone flow without an MCP call. Muse then makes an authenticated read from its own runtime. |
| Add ngrok over reachable Tailscale, then repeat with providers reversed | Repeated setup requests reuse the session. Authenticate over the new path to the same console. The original path still works. |
| Approval expires, or tunnel reports ready but Muse cannot reach it | Identify the failed step, retain both providers' settings, and recover using the working route or TV. |

References: [MCP Skills extension](https://modelcontextprotocol.io/extensions/skills/overview), [album and movie artwork](README.md#album-artwork), [game-preview audit and repair](GAMES-ARTWORK.md), [current Xbox MCP questions](MCP-QUESTIONS.md).
