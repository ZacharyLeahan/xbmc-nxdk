---
name: xbox-cooling
description: Explain Xbox temperature, fan speed and fan ownership. Diagnose a hot or noisy console, tune cooling for movie playback, and check temporary fan overrides.
---

For a temperature or fan question, call fan with action get_state. Read CPU and board temperatures, duty, fan_owner, controller_error, last_change and now_playing. Ownership is inferred from settings and the last accepted command. An unavailable sensor or unknown owner limits what you can conclude.

For "why is the fan low?", read thermals_history for the last 10 minutes. Compare the latest temperature with the target, then check whether duty rises as temperature rises. Name the owner:
- smc_auto means firmware chooses the speed. The configured Kodi target is inactive.
- kodi_curve means Kodi regulates temperature. A CPU below target can explain low duty. If it stays above target, check the trend, floor and controller error.
- kodi_manual means the configured fixed duty applies.
- server_manual means a temporary fixed override applies. Report remaining TTL and last_change. A single reading cannot establish equilibrium.

For movie night, check the trend during playback. Explain the tradeoff between noise and heat. A question about noise or a diagnosis only calls for reads. For a requested change, use fan.set_curve with target_temp_c and min_percent, fan.set_manual with percent and ttl_minutes, or fan.set_smc_auto to return control to firmware. A curve change persists. Manual defaults to 60 minutes and restores the previous mode on expiry or orderly shutdown. Normal manual bounds are 20 to 100 percent; do not infer force from a request for quiet. Use a shorter explicit TTL for a temporary test.

Read get_state after a change to verify ownership and duty. Compare fresh 15-second history samples with the pre-change readings before claiming the fan responded. If the Xbox was already below target or history is sparse, say what you observed and what remains uncertain.
