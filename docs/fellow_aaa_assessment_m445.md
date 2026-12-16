# FellowEngine — where it stands against AAA after milestone 445

Status: assessment, 2026-12-16. A follow-up to `fellow_gap_analysis_m230.md` (the last full comparison with AAA and
Unreal Engine) and `fellow_aaa_readiness.md`. The owner, today: "what have we been working on for days, how is it going,
when AAA quality?" The scores are judgment, as in m230 and the analyses after it: from FellowEngine's measured features
and Epic's published ones, not a benchmark.

## 1. Verdict

**Not AAA as an engine; AAA-class in its environment, its lights and its frame's pacing, on one platform.** Since
milestone 230 the three gaps the eye saw have narrowed: people instead of mannequins, a hierarchy of clusters for
geometric detail, shadowed lights cached, budgeted and drawn through virtual maps. None of them is closed. What
separates FellowEngine from an AAA production is now less the renderer than three things outside it: consoles, tools for
large teams, and content.

There is no date for "AAA quality". It is not a number of milestones:
* Part of the gap is not code. A game looks AAA through its art: scanned people, authored materials, dense worlds.
* Part needs a GPU to measure. Geometric detail and many shadowed lights are questions of frame cost, which lavapipe
  cannot answer.
* Part is a business matter. Consoles need their makers' SDKs and agreements.

## 2. The last week: the three renderers alike (milestones 397-445)

Godot has three renderers: Forward+ (desktop GPUs), Mobile (phones, weaker GPUs) and Compatibility (OpenGL: the web,
older phones). Each drew FellowEngine's scenes differently. Milestones 397-445 made Mobile and Compatibility draw what
Forward+ draws, each change behind an option that is off by default. They were measured on the suite's 61 scenes against
Forward+'s pictures, in levels of 255:

| | before | after milestone 445 |
|---|---|---|
| Mobile, mean outside GI | 2.88 (m434) | **0.015**; 57 of 61 scenes within a level |
| Compatibility | 7 of 49 scenes within 2 levels (m403) | **0.41** mean outside GI; 57 of 61 within 2 levels, 51 within one |

This makes a game look the same in a browser or on a phone as on a PC. It does not raise what Forward+ draws. What is
left there is GI, which neither renderer has.

## 3. Area by area

| area | m230 | now | why |
|---|---|---|---|
| weather, water, fire, smoke, snow, rain | ahead of Unreal | **ahead** | unchanged lead; now on all three renderers (m377) |
| procedural sound, acoustics | strong | strong | unchanged |
| frame pacing | comparable | **small** | the worst frames' causes found and removed one by one (m333-m354) |
| a player's first start | (not scored) | **medium-large** | 2.4 s with a warm driver; 93-147 s to the first frame on a driver that never saw the game, 24-43 s with an option that leaves draws out (m336-m344) |
| diffuse GI | medium | **small-medium** | SDFGI's leaks through thin walls closed, within 0.33-0.41 stops of a path tracer indoors; Lumen's surface cache sees thin geometry better |
| sun shadows | medium | **small** | virtual shadow maps: a texel a pixel at every distance, soft from the sun's size (m255-m264) |
| many shadowed lights | large | **small-medium** | static faces cached, a budget, virtual maps for spot and omni lights (an option, 2 ms over the atlas in the osteria); MegaLights' hundreds remain another class |
| local lights' look | (not scored) | **small** | sized lights, IES profiles, light functions, textured area lights (m303-m327) |
| geometric detail at scale | large | **medium** | a hierarchy of clusters as Nanite's (m237-m242); without a software rasteriser for tiny triangles or GPU-driven culling, and its frame cost unmeasured |
| characters as seen | the largest visible gap | **medium** | MakeHuman people with faces, eyes, moods, skin by region, period clothes, strand hair (m232-m253, m278-m290); still mid-poly bodies and simple skins, far from MetaHuman's scans |
| characters in motion | small-medium | small-medium | motion matching, physical reactions, pushing and being pushed (m352-m361) |
| materials | medium | **medium-small** | sheen, iridescence, glass, diffuse transmission, micro-shadows (m241-m273); no layered materials as Substrate |
| vegetation near the camera | (not scored) | **small-medium** | grass blades as strands, plants pushed aside and trampled, wind on all three renderers |
| the three renderers alike | (not scored) | **small** | section 2 |
| tools for agents and prototyping | (not scored) | **small** | a game driven step by step, a prototyping kit, 319 scenes of regression tests |
| tools for large teams | large | large | not worked on: out of scope by the owner's decision |
| platforms | large | large | Windows, Linux, Android and the web build; no consoles |
| content | very large | very large | none of its own beyond the showcase |

## 4. What an AAA project would hit first

1. **Characters close up.** Mid-poly bodies and simple skins read as AA next to scanned faces. The engine's side:
   skin shading (subsurface scattering tuned for skin), strand hair as the default, more detailed bodies.
2. **Geometric density.** The cluster hierarchy is the scheme; a software rasteriser and GPU-driven culling would make
   it Nanite-like, and only a GPU can say what it costs.
3. **A first start on a new machine**: 93-147 seconds before the first frame (24-43 with an option that leaves draws
   out), where AAA games compile while the player watches a menu.
4. **Consoles, team tools, content**: outside the engine's code, or out of scope.

## 5. What can move without a GPU

The owner asked for no GPU work. Correctness and the picture can be checked on lavapipe; frame cost cannot.

| step | checkable on lavapipe | needs the RTX |
|---|---|---|
| skin shading, close-up people | the picture, against references | its cost |
| GI quality (thin geometry, bounce) | against the path tracer, as m291-m292 did | its cost |
| GI on Mobile and Compatibility | the picture, against Forward+ | the cost on a phone |
| a software rasteriser for small triangles | correctness | whether it pays |
| the first start | the pipelines' order and count (m339) | the seconds |

## 6. Proposed next

Close the renderer series with milestone 445. Then, if the owner agrees, turn to the largest visible gap that lavapipe
can judge: the people close up (skin, hair as strands by default), measured against reference pictures.
