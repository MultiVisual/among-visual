# Effect catalogue

What our mods already do, how it works, and what you need to move it to another game.
"In repo" means there is reusable code here. The rest is a description to implement against the new game.

## Screen space (works almost anywhere)

| Effect | How it works | In repo |
|---|---|---|
| Parallax snowfall | 3 layers, sine sway, wind, drifts against camera motion | `modules/csharp/Winter.cs` |
| Garland, snow caps, icicles | discs, lines and triangles along an edge | `modules/csharp/Winter.cs` |
| Color grade | saturation, contrast, lift, shadow/highlight tint in one pass | `shaders/color_grade.hlsl` |
| Vignette, tint, edge frost | gradient quads over the frame, under the HUD | templates (vignette, tint) |
| Crosshair | 8 shapes, size, thickness, gap, outline | `templates/csharp-d3d9` |
| Watermark, FPS, clock, compass | draggable glass panels | both templates |
| Cursor trail | ring buffer of positions, alpha by age | no |
| Speedometer | arc gauge, value eased each frame | no |

## Needs depth and camera matrices

| Effect | How it works | In repo |
|---|---|---|
| Ambient occlusion, sun contact shadows | half resolution, then a depth-aware blur | `shaders/depth_post.hlsl` |
| Bloom, god rays | downsample chain; radial accumulation towards the sun | `shaders/depth_post.hlsl` |
| Water waves and reflections | screen-space ray march on anything below sea level | `shaders/depth_post.hlsl` |
| Distance haze | exponential fog with height falloff and sun tint | `shaders/depth_post.hlsl` |
| Ground snow | world position from depth, covers flat surfaces, skips roofs and characters | `shaders/world_snow.hlsl` |

## Needs game data (write per game)

| Effect | What the adapter has to supply |
|---|---|
| Hats, halos, wings, tails, pets | head position and facing of the character, a draw point inside the world pass so walls hide them |
| Whole-character skins | the renderers of the character to rest (`forceRenderingOff`), its movement, vent and kill state; pictures come from `blender/skins.py` |
| Skins in the cutscenes | the figure of the local player only: intro, own death, own meeting call, own ejection, victory, own body. The skin is a child of the body it stands in for |
| Santa hats on characters | head position in screen space; sprite from `SantaHat.Pixels` |
| Footprints in snow | foot positions and a ground height query |
| Falling snow in the 3D world | ground height around the player, cached in a grid and probed a few cells per frame |
| Custom sky, stars, aurora, fireworks | camera matrices and a draw point before the world geometry |
| Time and weather | the game's clock and weather state, restored on disable |
| Walk and dance animations | the game's animation system |
| Zoom, field of view, motion blur off | camera parameters |

For anything that reads character positions: draw cosmetics only on what the player can already see. Never draw through walls and never add boxes, lines or markers that reveal where someone or something is.
