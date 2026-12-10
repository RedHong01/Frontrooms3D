# Player data · Sources

Line 玩家数据与遥测调研 (`telemetry`), round 1, 2026-12-09. Each source is listed once.
- **READ** means the page was fetched and read, by this line or its two research agents on 12-09.
- **SUMMARY** means it was seen only in a search result or second-hand. Do not rest a decision on a SUMMARY row alone.
- The agents' working notes, with more detail per source, are outside the repo in `~/FrontRoomsVisualWork/telemetry/round1_web/` (`studio_practice.md`, `apple_collection.md`).
- No source was re-checked by a second agent (RULES rule 26).

## In the project (read 12-09)

- `Assets/Scripts/FrontRooms3DGame.cs` 5559-5586: `Event`, `EventsSession`, `SaveEvents`. READ.
  - The 98 `Event(...)` call sites across `FrontRooms3DGame*.cs` were listed by grep.
- `Assets/Scripts/Input/FrontRoomsLostWatch.cs`: the header and its values, read twice on 12-09 (v1 in the morning, v2 after 交互设计's 10:13 landing). READ. The lost watch's own design is `research/interaction/wayfinding/20_design.md` (交互设计).
- QA/Playtest review's 12-06 report, `/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsPlaytestWork/2026-12-06/REPORT_zh.md` (outside the repo), §3-§5. READ. It is that line's written report; the videos themselves were not opened here.
- QA/Playtest review's message to this line, 12-09, just after the 10:15 landing. It answers three questions: the moments that needed numbers the CSV lacks, each check against today's CSV, and what the players said (paraphrased). READ.
- `research/tutorial/10_proposal.md` §14.5, 教程设计's digest of that report. READ.
- `Assets/Scripts/FrontRoomsMap/FrontRoomsWarnLamps.cs`: the header (W1 bursts). READ.
- `FrontRoomsMap/FrontRoomsWayCueDriver.cs` (`SetStage`, `ArrowsTurned`), `Input/Phone/FrontRoomsPhone.cs` (its public events), `FrontRoomsHunter.cs` (`HunterState`). Grep only.
- `research/tutorial/30_playtest_plan.md` §1, §6, §8 and §9 (measures, privacy, what each result decides). READ.
- `Documentation/Course/DIARY12.md`: the 12-06 test objectives and the 8-question form. READ.
- `Tools/playtest_scan/README.md` (FR-PT 05). READ, the head only.
- `MAP_GENERATION.md`, the "Playtest rows (PH10)" bullet. READ.
- Red's questions came from three places:
  - Sections 4 and 5 of every `handoff/<line>.md`, read on 12-09.
  - A grep of `RED_ACTIONS.md`.
  - Red's own chat turns from 12-05 to 12-09, pulled with a copy of `session_digest.py` and a user-turn filter (first 220 characters of each turn). No transcript was read whole.
- Red's Mac run logs in `~/Library/Application Support/Red Wang/FRONTROOMSSS/`: 660 `events-*.csv` files, measured by script on 12-09.

## Studio practice

- *Halo 3: How Microsoft Labs Invented a New Science of Play.* C. Thompson, Wired 15.09, 2007. https://wirednews.pages.dev/2007/08/ff-halo-2 (a mirror of the Wired article). READ.
- *Data-Driven Games User Research.* Zimmermann et al., GUR workshop at CHI 2012, slides. https://www.slideshare.net/slideshow/data-driven-games-user-research-gurchi-2012/12870641. READ.
- *Tracking Real-Time User Experience (TRUE): a comprehensive instrumentation solution for complex systems.* Kim, Gunn, Schuh, Phillips, Pagulayan, Wixon, CHI 2008, pp. 443-452. https://dl.acm.org/doi/10.1145/1357054.1357126. SUMMARY: the full text returned 403.
- *TRUE Instrumentation: Tracking Real-Time User Experience in Games.* Game Usability, chapter 15, CRC 2008. https://www.microsoft.com/en-us/research/?p=588775. READ, the listing only.
- *Valve's Approach to Playtesting: the Application of Empiricism.* M. Ambinder, GDC 2009. https://cdn.fastly.steamstatic.com/apps/valve/2009/GDC2009_ValvesApproachToPlaytesting.pdf. READ.
- *Biofeedback in Gameplay.* M. Ambinder, Valve, GDC 2011. https://cdn.cloudflare.steamstatic.com/apps/valve/2011/ValveBiofeedback-Ambinder.pdf. SUMMARY.
- *Steamworks: Playtest.* Valve. https://partner.steamgames.com/doc/features/playtest. READ.
- *Steam Hardware & Software Survey*, press explainer. PCWorld. https://www.pcworld.com/article/3610739/how-to-make-your-pc-take-the-steam-hardware-survey.html. SUMMARY.
- *Gameplay Metrics in Game User Research: Examples from the Trenches.* Drachen, Canossa, Sørensen. Chapter 14 of *Game Analytics: Maximizing the Value of Player Data*, Springer 2013. https://cmps-people.ok.ubc.ca/bowenhui/game/readings/gameAnalyticsCh14.pdf. READ.
- *Game Analytics: Maximizing the Value of Player Data.* Seif El-Nasr, Drachen, Canossa (eds.), Springer 2013. https://www.springer.com/in/book/9781447147688. SUMMARY: the catalogue only.
- *Halo 3 heatmaps released*, on Bungie.net Career Stats, 2007. Prima Games. https://primagames.com/news/halo-3-heatmaps-released. SUMMARY.
- *Telemetry-Supported Game Design.* B. Weber, Game Developer, 2011. https://www.gamedeveloper.com/design/telemetry-supported-game-design. READ.

## Post-match prompts in commercial games

- Apex Legends match-quality survey. GameRiv. https://gameriv.com/apex-legends-players-mock-the-match-quality-survey-for-only-appearing-after-experiencing-the-worst-matches/. READ.
- Modern Warfare 2 post-match surveys. VideoGamer, 2023. https://www.videogamer.com/news/modern-warfare-2-post-match-surveys. READ.
- Overwatch "Rate This Match" removed; Kaplan explains. Blizzard Watch, 2017-06-02. https://blizzardwatch.com/2017/06/02/rate-match-removed-overwatch-jeff-kaplan-explains/. READ.
- Battlefield 2042 satisfaction surveys. NME. https://www.nme.com/news/battlefield-2042-satisfaction-surveys-aim-to-find-out-what-needs-improving-3111853. SUMMARY.
- Fortnite survey pop-ups. Sportskeeda. https://sportskeeda.com/fortnite/fortnite-survey-pops-player-s-screen-worst-possible-time. SUMMARY.

## Questionnaires

- *The Game Experience Questionnaire.* IJsselsteijn, de Kort, Poels, TU/e 2013. https://pure.tue.nl/ws/portalfiles/portal/21666907/Game_Experience_Questionnaire_English.pdf. READ.
- GEQ entry. Game-evaluation questionnaire repository. https://game-evaluation.github.io/questionnaires/repository/geq.html. READ.
- *Systematic Review and Validation of the Game Experience Questionnaire.* Law, Brühlmann, Mekler, CHI PLAY 2018, pp. 257-270. https://irf.fhnw.ch/entities/publication/aa7c48d2-a7cf-453b-8a96-9170498c1b90. READ: the record only; the abstract was seen via search.
- PENS entry. Game-evaluation questionnaire repository. https://game-evaluation.github.io/questionnaires/repository/pens.html. READ.
- PENS terms of use. Center for Self-Determination Theory. https://selfdeterminationtheory.org/player-experience-of-needs-satisfaction-pens/. READ.
- *miniPXI test-retest reliability.* Haider, Wallner, Gerling, Vanden Abeele, 2024. https://arxiv.org/html/2407.19516v1. READ.
- *miniPXI: Development and Validation of an Eleven-Item Measure of the PXI.* Haider et al., CHI PLAY 2022. https://research.tue.nl/en/publications/569f0a11-9582-4a96-945d-b6bb07c37e15. SUMMARY.
- *Development and Validation of the Player Experience Inventory.* Vanden Abeele, Spiel, Nacke, Johnson, Gerling, IJHCS 2020. https://lirias.kuleuven.be/2947937. SUMMARY.
- *Decoding Fear: Exploring User Experiences in VR Horror Games* (uses PANAS-X fear items). Zhang et al., 2023. https://arxiv.org/html/2312.15582v1. READ.

## Navigation and lostness

- Lostness, Smith 1996 (*Towards a practical measure of hypertext usability*, Interacting with Computers 8, 365-381), as explained in a UX article. https://uxdesign.cc/ux-metric-lostness-524998ccb215. SUMMARY.
- *Actionable Guidance Outperforms Map and Compass Cues in Demanding Immersive VR Wayfinding* (defines excess distance), 2026. https://arxiv.org/html/2603.17238v1. READ.
- Position sampling rates: F1 replay telemetry at about 4.5 Hz (https://f1-replay.readthedocs.io/en/latest/TELEMETRY.html) and MMORPG position updates at about 5 Hz. SUMMARY.

## Event schemas

- GameAnalytics event types. https://docs.gameanalytics.com/event-tracking-and-integrations/sdks-and-collection-api/api/event-types/. READ.
- AWS Game Analytics Pipeline schema reference, which keeps the schema version apart from the app version. https://aws-solutions-library-samples.github.io/guidance-for-game-analytics-pipeline-on-aws/references/schema-reference.html. SUMMARY.

## Apple: TestFlight, App Store Connect, privacy

- View tester feedback. App Store Connect Help. https://developer.apple.com/help/app-store-connect/test-a-beta-version/view-tester-feedback. READ.
- TestFlight overview. App Store Connect Help. https://developer.apple.com/help/app-store-connect/test-a-beta-version/testflight-overview. READ.
- Provide test information. App Store Connect Help. https://developer.apple.com/help/app-store-connect/test-a-beta-version/provide-test-information. READ.
- Beta feedback screenshot submissions and crash submissions, App Store Connect API.
  - https://developer.apple.com/documentation/appstoreconnectapi/beta-feedback-screenshot-submissions.md and the matching crash page. SUMMARY: only the index loaded.
  - Field list from a third-party mirror of Apple's OpenAPI spec, v4.3.1. https://artifacts.apis.io/ios/openapi/ios-betafeedbackcrashsubmissions-api-openapi.yml. READ.
- Developer forum report of beta feedback ingestion stopping for one app, 2026. https://origin-devforums.apple.com/forums/thread/832562. SUMMARY.
- App Store Review Guidelines, 5.1.1, 5.1.2 and 2.2. https://developer.apple.com/app-store/review/guidelines/. READ.
- App privacy details on the App Store. https://developer.apple.com/app-store/app-privacy-details/. READ.
- Manage app privacy. App Store Connect Help. https://developer.apple.com/help/app-store-connect/manage-app-information/manage-app-privacy. READ.
- User privacy and data use (App Tracking Transparency). https://developer.apple.com/app-store/user-privacy-and-data-use/. READ.
- Apple privacy manifest policy. Unity manual. https://docs.unity.com/en-us/engine/current/manual/platform-specific/iphone/ios-building-and-delivering/apple-privacy-manifest-policy. READ.
- Preventing insecure network connections (ATS). https://developer.apple.com/documentation/security/preventing-insecure-network-connections. SUMMARY: the page body did not load.
- UIFileSharingEnabled. https://developer.apple.com/documentation/bundleresources/information-property-list/uifilesharingenabled. SUMMARY.
- NSSharingServicePicker. https://developer.apple.com/documentation/appkit/nssharingservicepicker.md. SUMMARY.

## Analytics services

- Unity Analytics pricing. https://docs.unity.com/en-us/analytics/pricing-and-billing/pricing.md. READ.
- Unity Analytics privacy overview. https://docs.unity.com/en-us/analytics/privacy-and-consent/privacy-overview.md. READ.
- Unity Analytics, manage data privacy. https://docs.unity.com/en-us/analytics/privacy-and-consent/manage-data-privacy.md. READ.
- Unity Analytics custom events. https://docs.unity.com/en-us/analytics/events/custom-event.md. READ.
- Unity Analytics data access through Snowflake. https://docs.unity.com/ugs/en-us/manual/analytics/manual/data-access. READ.
- Unity Analytics FAQ and fair-usage limits. https://docs.unity.com/en-us/analytics/faq.md. SUMMARY.
- GameAnalytics pricing. https://www.gameanalytics.com/pricing. READ.
- GameAnalytics Unity event tracking. https://docs.gameanalytics.com/event-tracking-and-integrations/sdks-and-collection-api/game-engine-sdks/unity/event-tracking. READ.
- Google Analytics event collection limits. https://support.google.com/analytics/answer/9267744?hl=en. READ.
- Firebase Unity setup, including desktop support. https://firebase.google.com/docs/unity/setup. READ.
- Firebase, configure Analytics data collection on iOS. https://firebase.google.com/docs/analytics/configure-data-collection?platform=iOS. READ.
- PlayFab pricing. https://developer.microsoft.com/en-us/games/products/playfab/pricing/. READ.
- PlayFab mode overview (Foundation Mode). https://learn.microsoft.com/en-gb/gaming/playfab/get-started/mode-overview. READ.
  - Search results disagree on whether Development Mode still exists for new titles. Treat PlayFab's free tier as unsettled.

## Own endpoint and sharing

- Cloudflare Workers limits. https://developers.cloudflare.com/workers/platform/limits/. READ.
- Cloudflare R2 pricing. https://developers.cloudflare.com/r2/pricing/. READ.
- Apps Script quotas. https://developers.google.com/apps-script/guides/services/quotas. READ.
- Supabase pricing. https://supabase.com/pricing. READ.
- UnityNativeShare (MIT; Android and iOS; marked no longer maintained). yasirkula. https://github.com/yasirkula/UnityNativeShare. READ.

## Consent

- GDPR Article 7, conditions for consent (unofficial text). https://gdpr-info.eu/art-7-gdpr/. READ.
- GDPR Article 13, information to be provided. https://gdpr-text.com/en/read/article-13/. SUMMARY.
- No university IRB consent template was found in this round.
