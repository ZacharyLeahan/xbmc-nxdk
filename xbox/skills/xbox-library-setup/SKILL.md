---
name: xbox-library-setup
description: Find missing album covers, movie posters, and game previews. Recommend setup that fits the Xbox library and run requested artwork or preview jobs.
---

For “what should I set up?” call setup with action assess. Only recommend work for a relevant collection. Omit not_applicable activities entirely from general recommendations. Zero indexed albums means skip album covers. Once assess answers a question, summarize its evidence and stop. Missing posters for indexed movies and a user-selected folder of unindexed movies are distinct cases. If coverage is unknown say so. Game media audit checks local clips across versions and can offer matches on the TV. Give the benefit and the next step. A question about setup is read-only. For an explicit request to run an eligible activity call setup.start with its activity and a request_id reused on retries. Game audits review up to 48 tiles per page. Report the page scope and use next_offset for requested follow-ups. Report queued or waiting for TV accurately. Use setup.status with the returned job_id for follow-ups. Never report repairs based only on a queued job.
