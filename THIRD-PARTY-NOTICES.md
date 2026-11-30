# Third-party notices

Every third-party part used in Airport Dynasty Pro (Unreal Engine 5 edition), its licence and the credit it asks for.
The table below is for the whole game. Data used only for one airport site is in that site's own section at the end,
so a site can be removed together with its notices.

| Part | Licence | Commercial use | Credit |
|---|---|---|---|
| Unreal Engine 5 | Unreal Engine EULA (royalty 5% above $1M gross per product) | Yes | "Made with Unreal Engine" where the EULA asks |
| MetaHuman (Creator, characters, animation curves) | Part of the Unreal Engine EULA (UE 5.6+) | Yes | As the Unreal Engine EULA asks |
| Chromium Embedded Framework (CEF), shipped with Unreal's web browser view (shows the airline game's screens) | BSD 3-clause (Chromium: BSD and its listed third-party licences) | Yes | Licence text kept with the engine's CEF files |
| The airline game's own code and its third-party parts (the Android edition, shown in the web view) | See Airline-Manager-Pro-Babylon/THIRD-PARTY-NOTICES.md | Yes | As listed there |
| Cesium for Unreal 2.31.0 (the globe), by Cesium GS | Apache 2.0 | Yes | Licence text kept with the plugin; "Cesium" shown on screen |
| Copernicus DEM GLO-90 (world elevation) | Copernicus DEM licence (free, incl. commercial, with the credit) | Yes | On screen: "Copernicus DEM GLO-90 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA" |
| Satellite pictures (fallbacks): NASA Global Imagery Browse Services (GIBS): Landsat WELD global mosaic (NASA / USGS) and Blue Marble Next Generation (NASA Earth Observatory) | NASA imagery: free to use, no restrictions; credit requested | Yes | In the game's credit line when in use: "Imagery: NASA Global Imagery Browse Services (GIBS)…" |
| AMD FSR Upscaling plugin 4.1.1 for Unreal Engine (frame generation), by Advanced Micro Devices | MIT (plugin); AMD FidelityFX SDK binary redistribution licence (its libraries: free, binary only, no reverse engineering) | Yes | Copyright notices and licence texts kept with the plugin (Plugins/FSR/LICENSE, Source/fidelityfx-sdk/.../license.md) and shipped with the game |
| Sentinel-2 cloudless 2016 imagery (layer s2cloudless_3857 only), by EOX IT Services GmbH | CC BY 4.0 | Yes | "Sentinel-2 cloudless 2016 (s2maps.eu) by EOX IT Services GmbH, contains modified Copernicus Sentinel data 2016", shown on screen |
| Kokoro-82M v1.0 (the announcer's voice), by hexgrad; its quantised ONNX build from kokoro-onnx by thewh1teagle | Apache 2.0 (model); MIT (ONNX build) | Yes | Licence texts shipped with the game in Content/Voice (LICENSE-Kokoro-Apache-2.0.txt, LICENSE-kokoro-onnx-MIT.txt) |
| misaki British pronunciation dictionary (the announcer's words), by hexgrad; modified: dictionaries merged, default pronunciations only | Apache 2.0 | Yes | Licence text shipped in Content/Voice (LICENSE-misaki-Apache-2.0.txt) |
| Chatterbox TTS (the people's voices), by Resemble AI; its ONNX build onnx-community/chatterbox-ONNX (re-saved as single-file graphs, Tools/chatterbox_ref.py) | MIT (model and ONNX build) | Yes | Licence text shipped in Content/Voice/Chatterbox (LICENSE-Chatterbox-MIT.txt) |
| Voice reference recordings for Chatterbox (Content/Voice/Chatterbox/voices: only the speech encoder's numbers per voice, no audio shipped; 176 voices, list and checks in voices.json): CSTR VCTK Corpus 0.92 speakers p231 p232 p236 p248 p294 p299 p300 p307 p312 p318 p336 p339 s5, by Junichi Yamagishi, Christophe Veaux, Kirsten MacDonald (University of Edinburgh, CSTR); The LJ Speech Dataset by Keith Ito and Linda Johnson; Crowdsourced high-quality Nigerian English speech data set (OpenSLR SLR70, Google; Guevara-Rukoz et al. 2020), 12 women and 12 men; GLOBE (Wang et al. 2024, huggingface.co/datasets/MushanW/GLOBE), made from Mozilla Common Voice 14.0 English, 138 speakers (S_000093 S_000233 S_000253 S_000328 S_000575 S_000611 S_000702 S_001000 S_001174 S_001179 S_001206 S_001283 S_001429 S_001636 S_001672 S_001791 S_002020 S_002036 S_002088 S_002817 S_002904 S_002948 S_003287 S_003341 S_003503 S_003513 S_003705 S_003774 S_003836 S_004168 S_004474 S_004993 S_005055 S_005280 S_005303 S_005335 S_005420 S_005514 S_005611 S_005729 S_006534 S_006791 S_007550 S_007638 S_007693 S_007725 S_007990 S_008077 S_008379 S_008445 S_008558 S_008652 S_009101 S_009107 S_009431 S_009559 S_009933 S_010067 S_011326 S_011341 S_011410 S_011576 S_011860 S_011904 S_011984 S_012020 S_012286 S_012372 S_012410 S_012470 S_012680 S_012725 S_012856 S_012866 S_012907 S_013035 S_013051 S_013109 S_013115 S_013132 S_013140 S_013150 S_013175 S_013253 S_013311 S_013408 S_013803 S_014048 S_014199 S_014402 S_014984 S_015129 S_015863 S_015915 S_015948 S_016123 S_016308 S_016330 S_016385 S_016440 S_016639 S_017239 S_017687 S_017707 S_017923 S_018102 S_018579 S_018660 S_018863 S_019373 S_019378 S_019585 S_019819 S_020100 S_020236 S_020384 S_020536 S_020756 S_020849 S_020983 S_021105 S_021295 S_021317 S_021398 S_021501 S_021507 S_021772 S_022062 S_022155 S_022368 S_022483 S_022525 S_022541 S_022623 S_022651 S_022907 S_023286 S_023419) | VCTK: CC BY 4.0; LJ Speech: public domain; SLR70: CC BY-SA 4.0 (the voice files made from it are shared under the same licence); GLOBE / Common Voice: CC0 1.0 | Yes | In the game's credits: "Voices based on the CSTR VCTK Corpus (University of Edinburgh), CC BY 4.0, and the Crowdsourced Nigerian English speech data set (Google, OpenSLR 70), CC BY-SA 4.0; further voices from Mozilla Common Voice via GLOBE (CC0)"; LJ Speech and CC0 need none |
| ONNX Runtime (runs the voice model), through Unreal Engine's Neural Network Engine | MIT | Yes | Licence text kept with the engine's NNERuntimeORT plugin |
| ESA WorldCover 10 m 2021 v200 (the land cover on the globe, downloaded with the world's terrain: Tools/MakeLandCover.py); modified: the classes turned into natural colours and averaged into picture tiles | CC BY 4.0 | Yes | On screen when shown: "Land cover: ESA WorldCover 2021 © ESA WorldCover project, contains modified Copernicus Sentinel data (2021) processed by the ESA WorldCover consortium, CC BY 4.0" |
| Blender's bundled font (Inter, by Rasmus Andersson), its letter shapes made into the taxi's plate and roof-sign lettering (Art/Taxi) | SIL Open Font License 1.1 | Yes | Licence text kept with Blender; not needed in the game's credits |
| DejaVu Sans Bold and DejaVu Sans (the DejaVu fonts team), the lettering drawn into the start-up splash pictures (Content/Splash, Art/Icon/make_brand_images.py) | Bitstream Vera / DejaVu free licence (any use, including commercial) | Yes | Licence text with the fonts |

## Ground scans - Poly Haven (CC0)
asphalt_04 (Sergej Majboroda, Jenelle van Heerden), asphalt_02 (Rob Tuytel), concrete_floor_worn_001 (Dimitrios Savva,
Rico Cilliers), brushed_concrete_04 (Amal Kumar), aerial_grass_rock (Rob Tuytel), sparse_grass (Amal Kumar), grass_ground (Charlotte Baglioni), from https://polyhaven.com, CC0 1.0 (public domain). The airfield's
asphalt and concrete and the pavement edges (Art/Ground/Scans, Tools/set_ground.py, Tools/set_edge_bands.py).

## Cargo terminal textures - ambientCG and Poly Haven (CC0)
Paint004, Metal011, Metal027, Rubber004 from https://ambientcg.com (Art/GPU/Textures) and asphalt_02,
concrete_floor_worn_001, brushed_concrete_04 from https://polyhaven.com (Art/Ground/Scans), all CC0 1.0 (public domain),
are the base of the cargo terminal's colour, normal and roughness maps (Art/CargoTerminal/make_cargo_textures.py, which
draws the panel joints, seams, door sections, glazing bars and markings on them itself).

## MetaRoad Free - udrive (Ivan Zhukov), Fab Standard License
MetaRoad 3.3.0 (https://www.fab.com/listings/a425c08b-d82a-4b42-ab94-101c3eb23f28), installed to Unreal Engine 5.7 from
the owner's Fab library. Licensed under the Fab Standard License (https://www.fab.com/eula): used to author and bake the
airport's, the road's and the town's road network (Tools/build_roads.py); baked roads ship as static meshes, the plugin
is packed for its run-time road graph only. The plugin itself is not redistributed on its own.

## Apron bus sounds - Freesound (CC0)
Art/Sounds/ApronBus (made by Tools/make_apron_bus_sounds.py): recordings by felix.blume (electric trolleybus), BabelFishTank
(bus door), Filmscore (air brakes), derjuli (electric motor), pkri (scooter motor), tt_runscript (contactors), evsecrets
(EV ready beep), nuckan (pump motor), Disasteradio (reverse beeper), Camilo_Vargas13 (horn), from https://freesound.org,
CC0 1.0 (public domain); each sound's page and what was taken from it is in Art/Sounds/ApronBus/SOURCES.md. The AVAS
tone, door chime, indicator relay, A/C fans, motor tones and door thud are our own synthesis.

## Cargo terminal sounds - Freesound (CC0)
Art/Sounds/CargoTerminal (made by Tools/make_cargo_sounds.py): recordings by kyles (rain on a metal roof, warehouse room
tone), chillaquil (rain under a metal roof), jaegrover (outdoor heating and ventilation unit), HECKFRICKER (ventilation
outlet) and monotraum (office printer), from https://freesound.org, CC0 1.0 (public domain); each sound's page is in
Art/Sounds/CargoTerminal/SOURCES.md. Its doors reuse the fire station's door and the jetway's service door sounds.

## Office door knock - Freesound (CC0)
Art/Sounds/Office/Knock.wav (made by Tools/make_office_knock_sound.py): "Knocking On a Wooden Door" by ExplosiveTamale,
https://freesound.org/people/ExplosiveTamale/sounds/448359/, CC0 1.0 (public domain); details in Art/Sounds/Office/SOURCES.md.

## A320 model - FlightGear A320-family (GNU GPL v2)
Art/A320/A320.glb (made by Art/A320/make_a320_fg.py and Art/A320/clean_fg_textures.py) is the A320-200 CFM 3D model and
textures of the FlightGear A320-family, https://github.com/legoboyvdlp/A320-family, Copyright (c) 2025 Josh Davidson,
Jonathan Redpath, merspieler, Matthew Maring, Thorsten Herrmann, Semir Gebran (3D and textures: Semir Gebran/CaptB),
licensed under version 2 of the GNU General Public License (full text: LICENSE in that repository). Changed for the game:
turned and moved into the game's frame, parts renamed, hinge points set, parts moved a hair apart; livery, airline marks,
registration and engine/maker texts painted out (plain white fuselage, grey tail). The changed model and the two scripts
are available under the same licence. Changed again 2026-11-30: the cabin windows cut through the skins on their
painted outlines (Tools/cut_a320_windows.py, also available under the same licence) and FlightGear's plain cabin lining
moved into its own part. The new cabin (Art/A320/Cabin/) is our own work, not part of the FlightGear model. The game's own earlier A320 is kept as Art/A320/A320-own.glb.
The A320's sounds, Art/Sounds/A320/*.wav (engines, gear, flaps, APU, packs, touchdown, wheels, pushback, cabin chime and
cabin announcements), are from the same FlightGear A320-family package's Sounds/ folder (SASA CFM56B, SASA, Effects,
Cockpit, Announce), same copyright holders, GNU General Public License version 2; only renamed (list:
Art/Sounds/A320/SOURCES.md).

## Meshy models (owner's own)
The models listed in Art/MeshyIntake/README.md (lorry, cargo vehicles, aircraft, received 2026-11-26) were made by the
owner with Meshy AI (https://www.meshy.ai) on a paid plan that includes commercial use; the owner holds the rights to
use them in the game. No real brand names, logos or liveries are carried over onto the game models.

## Music
- The title music (title.mp3): made by the owner with Suno AI on a Pro plan, which gives him full ownership and commercial use; safe to use everywhere, including live streams on YouTube and elsewhere (owner, 2026-11-20). Every future soundtrack is listed here with its source and licence.

# Site: Iceland airport (BIAP) - remove with the Iceland site

| Part | Licence | Commercial use | Credit |
|---|---|---|---|
| Faroe Islands elevation model: DSM hæddarmodell 2015 (10 m), by the Faroese Environment Agency, Umhvørvisstovan (foroyakort.fo) | Føroyakort terms (June 2019): free use incl. commercial, with credit | Yes | In the game: "Data from the Faroese Environment Agency, Umhvørvisstovan: DSM hæddarmodell 2015, November 2026"; terms: https://foroyakort.fo/um-foeroyakort/terms-and-conditions-in-english |
| ÍslandsDEM (Iceland elevation model, 10 m), by Náttúrufræðistofnun / Landmælingar Íslands (LMÍ) | CC BY 4.0 | Yes | "ÍslandsDEM © Landmælingar Íslands, CC BY 4.0" |
| ESA WorldCover 10 m 2021 v200 (the sea's outline round the airport, Content/Data/ocean.bin); modified: the open sea traced into a water surface | CC BY 4.0 | Yes | "© ESA WorldCover project 2021 / Contains modified Copernicus Sentinel data (2021) processed by ESA WorldCover consortium" |

# Site: Chablais Airport (Switzerland) - remove with the Chablais site

- Heights: swissALTI3D (0.5 m) and aerial photos: SWISSIMAGE 10 cm - source: swisstopo (Federal Office of Topography),
  open government data, free use including commercial, attribution "© swisstopo". Downloaded 2026-11-20 from data.geo.admin.ch.
- French side of the map: RGE ALTI 1 m heights and BD ORTHO 20 cm photos - source: IGN (Institut national de l'information
  géographique et forestière), Licence Ouverte / Open Licence 2.0 (Etalab), commercial use allowed with attribution "© IGN".
  Downloaded 2026-11-20 from data.geopf.fr.

## Megaplant Library (Tree_Baltic_Pine, Shrub_Greasewood) - Fab Standard License
Copied unchanged from the owner's Fab downloads (UE project MyProject) to Content/Megaplant_Library, same /Game paths.
Licensed under the Fab Standard License (https://www.fab.com/eula); shipped only inside the game, not on its own.
Not drawn yet: the Baltic Pine trees are skeletal saplings (1-4 m), which the instanced site trees cannot use.

## Pine Imposter Pack - Fab Standard License
Copied from the owner's Fab downloads (UE project MyProject) to Content/Pine_Imposter_Pack, same /Game paths; the ten
SM_Imposter meshes have Nanite switched on (Tools/enable_tree_nanite.py). Licensed under the Fab Standard License
(https://www.fab.com/eula); used for the conifers round the airport (Source/.../SiteTrees.cpp), not redistributed on its own.

## Inter (Blender's built-in text font) - SIL Open Font License 1.1
The seat-row placards in the A320 cabin (Art/A320/Cabin/a320cabin.glb) carry row numbers and seat letters made from
Blender's built-in text font, Inter (https://rsms.me/inter/), Copyright (c) 2016 The Inter Project Authors, licensed
under the SIL Open Font License 1.1 (embedding and commercial use allowed); the letters are geometry in the model.
