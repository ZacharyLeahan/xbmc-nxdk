---
name: xbox-find-content
description: Find and play Xbox games, movies, albums or individual tracks. Check save slots and resume options.
---

For a game title call games.search with query once. Combine with platform or year filters if needed. For movies use media.search and for albums use media.search_albums. If the type is unspecified search all three. The names before the dot are MCP tools and the rest are actions. Keep the returned IDs. Distinguish an unavailable library from zero results. A search alone never changes the TV. For an explicit request to show games use games.show_results with the same query and filters. Use games.focus only on an existing results wall.

Disambiguate titles, movie years and installed versions. For an explicit playback request use media.play_movie with movie_id or media.play_album with album_id. For one song, inspect media.album_details and pass its string track id as track_id with the same album_id to media.play_track. Never substitute the whole album. Check media.now_playing after a queued response. Use resume only for a paused player.

Before launch, explain that opening a game exits Kodi and interrupts its MCP connection. Use games.details to resolve game_id and version_index. For saved progress, call games.save_states with the same ID and version. A native save loads inside the game. For an emulator slot marked direct, pass its number as save_slot to games.launch only when the user asks to resume it. For other slots explain the in-game handoff and ask before starting normally. Never retry a failed resume as a fresh launch. A queued launch is not evidence that a slot loaded.
