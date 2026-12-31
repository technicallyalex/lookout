# lookout product decisions

Baseline for RC11, recorded 2026-12-31 from the user decisions in this project
and the published v1.0.0-rc.10 tag (b71a3b0). Dates below identify the baseline
or the decision source where the original request has no timestamp.

| Source | Retired behavior | Retained behavior |
| --- | --- | --- |
| RC10, “get rid of the display mode setting” and streamlined settings | Display mode selector, Show metrics switch, separate Appearance page | Panel detail, individual stats, icons and graphs, and theme controls under Panels. Old dock IDs migrate to Panels and text stats. |
| RC10, “get rid of the panel blur setting and functionality” and “get rid of the panel outer glow effect” | Background blur and alert glow | Opacity, Blur as a transition only, and theme-based warning and critical colors. |
| RC10, dock and settings cleanup | Dock logo, settings title bar logo, corner artwork, panel order arrows, GitHub Releases button | About branding, Check for updates, drag ordering and dock status. |
| RC10, automatic alerts and capture privacy requests | Manual alert duration and frame thresholds, automatic changes to OBS scenes or sources | Automatic recovery, configurable free-space percentage, private panels by default and explicit capture opt-in. |
| RC10, branding cleanup | Sentinel product and legacy plugin payload | lookout only. Legacy detection is for upgrade cleanup. |
| RC11, game hover confirmation and alert audit fixes | Blanket hover exclusion for fullscreen windows and indefinite dismissal | Hovered panel or All panels, optional hidden pointer, point-lock protection and one-minute reminders for ongoing problems. |

Before shipping, compare the settings, defaults, migration tests, documentation
and installer contents against this list. Update it when a decision changes.
