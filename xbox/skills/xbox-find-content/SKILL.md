---
name: xbox-find-content
description: Search the Xbox for movies, music albums, and installed games. Play a selected album or game by ID when the user asks to play it.
---

For an unspecified media type search all three catalogs. Call media.search for movies and media.search_albums for albums with the user's query. Use games.filter_values with field title and the query substring to discover matching titles, then games.search with a title filter. Arguments use an action field; the MCP tool names are media and games. Distinguish an unavailable library from an empty result. Label each result by type and keep its returned ID. For details or an explicitly requested playback use that ID. If “play that” could refer to several items, ask which. A search alone never starts playback or changes the TV.

Before launching a game, tell the user that launching exits Kodi and interrupts its MCP connection until Kodi returns.
