# Sources · CONTROLS settings research (交互设计, 2026-12-09)

The numbered sources of 10_research.md (section 7), as they were opened; [search summary] marks a source seen only through a search engine's summary, [community] a forum or fan source.


Guidelines and platform guidance
- [S1] Xbox Accessibility Guideline 107, Input (archived page, updated 2026-12-02; current copy on docs.xbox.com): https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/107
- [S2] XAG 117, Visual distractions and motion: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117
- [S3] XAG 110, Haptic feedback: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/110
- [S4] XAG 102, Contrast: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/102
- [S5] Game Accessibility Guidelines, full list (titles, categories, levels): https://gameaccessibilityguidelines.com/full-list/
- [S6] GAG, Include an option to adjust the sensitivity of controls: https://gameaccessibilityguidelines.com/include-an-option-to-adjust-the-sensitivity-of-controls/
- [S7] GAG, Allow controls to be remapped / reconfigured: https://gameaccessibilityguidelines.com/allow-controls-to-be-remapped-reconfigured/
- [S8] GAG, Include assist modes such as auto-aim and assisted steering: https://gameaccessibilityguidelines.com/include-assist-modes-such-as-auto-aim-and-assisted-steering/
- [S9] GAG, Avoid (or provide option to disable) any difference between controller movement and camera movement: https://gameaccessibilityguidelines.com/avoid-or-provide-option-to-disable-any-difference-between-controller-movement-and-camera-movement/
- [S10] GAG, FOV default: https://gameaccessibilityguidelines.com/if-the-game-uses-field-of-view-3d-engine-only-set-an-appropriate-default-for-the-expected-viewing-environment/ and FOV adjustable (title from the full list): https://gameaccessibilityguidelines.com/if-the-game-uses-field-of-view-3d-engine-only-allow-a-means-for-it-to-be-adjusted/
- [S11] GAG, Give a clear indication that interactive elements are interactive: https://gameaccessibilityguidelines.com/give-a-clear-indication-that-interactive-elements-are-interactive/
- [S12] GAG, Include toggle/slider for any haptics: https://gameaccessibilityguidelines.com/include-toggle-slider-for-any-haptics/
- [S13] GAG, Provide a choice of cursor / crosshair colours / designs [search summary]: https://gameaccessibilityguidelines.com/provide-a-choice-of-cursor-crosshair-colours-designs/
- [S14] Apple Human Interface Guidelines, Game controls (read from the HIG data feed; change log 2025-06-09): https://developer.apple.com/design/human-interface-guidelines/game-controls
- [S15] Apple Support, Connect a wireless game controller (customise buttons per game, iOS/iPadOS 16+) [search summary]: https://support.apple.com/en-us/111099 ; https://support.apple.com/guide/iphone/connect-a-game-controller-iph9d38dd45f/ios
- [S16] Apple Support, Connect a game controller to Mac (System Settings › Game Controllers, macOS 13+) [search summary]: https://support.apple.com/guide/games/connect-a-game-controller-devf8cec167c/mac
- [S17] Android, Google Play Games Level Up user-experience guidelines (LU-IC-GAA, LU-IC-EAD): https://developer.android.com/games/guidelines

First-party accessibility menus
- [S18] Naughty Dog, The Last of Us Part II accessibility features detailed: https://www.naughtydog.com/blog/the_last_of_us_part_ii_accessibility_features_detailed
- [S19] PlayStation Blog, The Last of Us Part I full list of accessibility features (2022-08-26): https://blog.playstation.com/2022/08/26/the-last-of-us-part-i-full-list-of-accessibility-features/
- [S20] PlayStation, God of War Ragnarök accessibility options: https://www.playstation.com/en-gb/games/god-of-war-ragnarok/accessibility/
- [S21] PlayStation Blog, Marvel's Spider-Man 2 accessibility: https://blog.playstation.com/?p=384830

PC conventions and horror games
- [S22] PCGamingWiki input and video tables (wikitext via https://www.pcgamingwiki.com/w/api.php?action=parse&page=TITLE&prop=wikitext): https://www.pcgamingwiki.com/wiki/Alien:_Isolation , https://www.pcgamingwiki.com/wiki/Amnesia:_The_Bunker , https://www.pcgamingwiki.com/wiki/Outlast , https://www.pcgamingwiki.com/wiki/Phasmophobia , https://www.pcgamingwiki.com/wiki/Firewatch , https://www.pcgamingwiki.com/wiki/Resident_Evil_7:_Biohazard , https://www.pcgamingwiki.com/wiki/Resident_Evil_Village , https://www.pcgamingwiki.com/wiki/Dying_Light
- [S23] PCGamingWiki, Glossary: Mouse acceleration (also covers raw input and smoothing): https://www.pcgamingwiki.com/wiki/Glossary:Mouse_acceleration
- [S24] Can I Play That?, Amnesia: The Bunker ramps up accessibility in recent patch (2024-01-11): https://caniplaythat.com/2024/01/11/amnesia-the-bunker-ramps-up-accessibility-in-recent-patch/
- [S25] Feral Interactive, Alien: Isolation (Android) FAQ: https://www.feralinteractive.com/en/faqs/alienisolation/latest/android/
- [S26] K. Giguere, Create better game settings options (handy checklist), Game Developer, 2018-11-12: https://www.gamedeveloper.com/design/create-better-game-settings-options-handy-checklist-

Engines and platforms
- [S27] Unity Input System: Gamepad manual (dead zones, rumble support) https://docs.unity3d.com/Packages/com.unity.inputsystem@1.14/manual/Gamepad.html ; InputSettings (defaultDeadzoneMin 0.125, Max 0.925, press point 0.5) https://docs.unity3d.com/Packages/com.unity.inputsystem@1.14/api/UnityEngine.InputSystem.InputSettings.html
- [S28] MDN, Element.requestPointerLock (unadjustedMovement): https://developer.mozilla.org/en-US/docs/Web/API/Element/requestPointerLock
- [S29] Unity discussions and issue tracker on raw and macOS mouse delta [search summaries]: https://discussions.unity.com/t/new-input-system-get-raw-mouse-delta-from-wm_input/857382 ; https://issuetracker.unity.com/issues/23806/pointer-delta-under-reports-movement-when-compared-to-pointer-position-on-macos
- [S30] Valve, Source SDK 2013, `CBasePlayer::FindUseEntity` and `PLAYER_USE_RADIUS`: https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/baseplayer_shared.cpp , https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/baseplayer_shared.h
- [S31] Unity XR Interaction Toolkit, XRRayInteractor (cone cast, sphere cast) https://docs.unity3d.com/Packages/com.unity.xr.interaction.toolkit@3.1/api/UnityEngine.XR.Interaction.Toolkit.Interactors.XRRayInteractor.html ; default values from the package source mirror https://github.com/needle-mirror/com.unity.xr.interaction.toolkit (Runtime/Interaction/Interactors/XRRayInteractor.cs, Runtime/Interaction/Interactors/Casters/CurveInteractionCaster.cs)

Research
- [S32] S. Bateman, R. Mandryk, C. Gutwin, Investigation of Targeting-Assistance Techniques for Distant Pointing with Relative Ray Casting, Univ. of Saskatchewan TR 2009-03: https://www.cs.usask.ca/documents/technical-reports/2009/TR-2009-03.pdf
- [S33] R. Mandryk, C. Gutwin, Perceptibility and utility of sticky targets, Graphics Interface 2008: https://graphicsinterface.org/proceedings/gi2008/gi2008-9
- [S34] A. Worden et al., Making computers easier for older adults to use: area cursors and sticky icons, CHI 1997: https://sites.cc.gatech.edu/gvu/people/faculty/hudson/papers/older_adults/cursors_paper.html
- [S35] R. Vicencio-Moreira et al., The effectiveness (or lack thereof) of aim-assist techniques in first-person shooter games, CHI 2014, doi:10.1145/2556288.2557308 [abstract via search only]
- [S36] J. Jandali Refai, S. Bateman, M. Fleming, External Assistance Techniques That Target Core Game Tasks for Balancing Game Difficulty, Frontiers in Computer Science 2020: https://www.frontiersin.org/article/10.3389/fcomp.2020.00017/full

Interactable signalling
- [S37] Unity Learn, Practical game accessibility: Important information and communication: https://learn.unity.com/course/practical-game-accessibility/unit/design-and-development/tutorial/important-information-and-communication
- [S38] Dread Central, Why does Resident Evil 4 Remake have yellow paint? (2023-04-13): https://www.dreadcentral.com/editorials/492159/why-does-resident-evil-4-remake-have-yellow-paint/
- [S39] Frictional Games forum, Amnesia hand cursor [community, search summary]: https://forum.frictionalgames.com/printthread.php?tid=53661
- [S40] Halo Waypoint, Guide to Halo Infinite game settings (centre dead zone, max input threshold) [search summary; page 403]: https://support.halowaypoint.com/hc/en-us/articles/4407649252116-Guide-to-Halo-Infinite-Game-Settings

Project research already in the repository (course folder, `Frontrooms3D/Documentation/`)
- [S41] `research/touch/02_guidelines_patterns_unity.md` (§4.2 dead zones, §4.3 look gain, §4.11 interaction magnetism, R11c, R16), `research/touch/01_shipped_games.md`, `research/interaction/settings/IA.md`, `research/interaction/settings/reports/R3_access_components.md`, `research/interaction/device_prompts/10_research.md`, `research/computer_ui/30_crosshair_grammar.md`, `TOUCH_CONTROLS.md`, `INTERACTION_DESIGN.md`, `DISPLAY_SETTINGS.md`.
