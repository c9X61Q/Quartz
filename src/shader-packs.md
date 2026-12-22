# OptiFine shader packs in Quartz

Open **Options → Video Settings → Shader Packs**, then choose a pack folder or a ZIP with `shaders/` at its root. The menu shows progress while Quartz imports and compiles the pack in a worker. The current pack stays active until its replacement is ready. A failed import leaves the current selection and saved path in place. A successful choice takes effect without restarting. Quartz restores the saved path in the background after the client window opens. Use **Shaders** or **F4** in play to toggle the selected pack for the current session. **Clear Pack** removes the saved selection. A command line selection applies to the current launch and overrides the saved path.

Qt Shader Baker (`qsb`) compiles the pack on selection for the OpenGL and Vulkan backends. Quartz looks next to the game executable, in Qt's executable directories, on `PATH`, and in the local tool paths used by the workspace build. Set `QUARTZ_QSB` to override the lookup. The workspace's local copy works with a separate build directory.

```bash
export LC_ALL=C.UTF-8
export QUARTZ_QSB="$PWD/.local/tools/qsb"
./build/quartz --opengl --shader-pack tests/shader-packs/flip-invert
./build/quartz --vulkan --shader-pack tests/shader-packs/depth
```

The Qt GUI private dependency supplies the ZIP and QRhi APIs. A local installation can place its matching Qt `qsb` next to `quartz` or set `QUARTZ_QSB`. The Mellow profile also uses the system `cpp` to preprocess the pack's 1.8.9 branch.

## Supported OptiFine subset

- Required `shaders/final.vsh` and `shaders/final.fsh`. Optional paired `composite.vsh` / `composite.fsh` and `composite1` through `composite99`, up to seven composite stages, run in numeric order. Gaps in numbering are allowed.
- One full-size RGBA8 color buffer. `colortex0` and `gcolor` sample Quartz's completed 3D scene, or the output of the preceding composite pass. The two color textures alternate on composite passes. Each pass writes one `vec4` at location zero. Use `gl_FragColor`, `gl_FragData[0]` or an explicit location-zero fragment output. A `DRAWBUFFERS` or `RENDERTARGETS` directive may specify just `0`.
- `depthtex0` and `gdepthtex` sample the same R32F copy of scene depth through all passes. It contains Quartz's window-space depth with clear value 1. Quartz uses a depth range of 0.1 to 1 for the world and a nearer range for the first-person hand. Scene elements drawn without depth writes do not add their own depth. The value cannot be linearized with Minecraft's projection uniforms.
- GLSL compatibility syntax from versions 120, 130, 140, 150 and 330, translated into a restricted fullscreen shader interface. Fullscreen vertices and their UVs range over the unit square in OpenGL orientation. Supported built-ins include `gl_Vertex`, `gl_VertexID`, `gl_MultiTexCoord0`, `gl_TexCoord[0]`, `gl_TextureMatrix[0]`, `gl_Color`, `ftransform()` and the fullscreen model-view and projection matrices. Use matching single `float` or `vec2`–`vec4` varying declarations. The fragment stage can sample with `texture` / `texture2D` (two arguments), `textureLod` / `texture2DLod`, or `texelFetch`. These use the pack's OpenGL coordinate convention on both backends. `gl_FragCoord.xy` is in pixels from the lower left.
- Plain uniform declarations for floats `viewWidth`, `viewHeight`, `aspectRatio`, `frameTime`, `frameTimeCounter`, and int `frameCounter`. Dimensions are physical render pixels. Time is in seconds, with `frameTimeCounter` wrapping at 3600 seconds and `frameCounter` wrapping at 720720 world frames.
- Relative includes and OptiFine-style `#include "/lib/filename.glsl"` rooted at `shaders/`. Expanded source per stage is capped at 256 KiB and include nesting at 16 files. Textures use nearest filtering, clamp to edge, and a single mip level.

Post passes run after the 3D scene and hand and before Qt paints the HUD, menus and chat. A source or compiler error in the picker preserves the current selection. If a GPU cannot create the requested passes, Quartz presents the regular world and shows the error in Shader Packs.

## Compatibility limits

For general packs, this is the fullscreen post-processing portion of the OptiFine format. Pack replacements for terrain or other `gbuffers_*` stages, extra color attachments, shadow maps, separate depth snapshots, translucent and entity buffers, depth linearization uniforms, per-dimension variants, custom textures, mipmaps, and temporal history are missing. `shaders.properties` features, pack options and OptiFine macros, profiles, compute, geometry and tessellation stages, and Minecraft world, camera, weather, lighting and material uniforms are also missing. Expect many complete OptiFine packs to require those interfaces. Shader input declarations, varying syntax, and texture functions beyond the listed subset can require source changes. The general fullscreen importer was tested with the authored fixtures included here. Mellow uses the separate profile below.

Outside the Mellow profile, the importer rejects unsupported dimension layouts and known non-fullscreen stage types before it starts `qsb`. The diagnostic lists stages **declared** in the package, preferring `shaders/world0/` when present. It does not evaluate pack options, so a listed stage can be disabled by default. A `dimension.properties` mapping is also rejected: choosing root shaders in its place can silently select the wrong program set. Moving a dimension's `final` files to the root does not supply the inputs those files expect.

The stage and buffer names follow the [OptiFine shader interface](https://github.com/sp614x/optifine/blob/master/OptiFineDoc/doc/shaders.txt). For the unit quad and read/write buffer behavior, see Iris's [fullscreen quad](https://github.com/IrisShaders/Iris/blob/1.21.1/common/src/main/java/net/irisshaders/iris/pathways/FullScreenQuadRenderer.java) and [composite pipeline](https://github.com/IrisShaders/Iris/blob/1.21.1/common/src/main/java/net/irisshaders/iris/pipeline/CompositeRenderer.java).

## Mellow v3.5.1: default Overworld

Quartz runs the original Mellow v3.5.1 ZIP on OpenGL and Vulkan with the shipped Overworld options. It recognizes the audited archive by SHA-256 (`6bc01807b1b7792d9bbbebea33dae7d8ee7154d505e8209ae288246b8d9dcc81`), reads it in place, and stages translated shaders in a temporary directory. Selecting the original ZIP uses `shaders/world0/` as mapped by the pack's `dimension.properties`. The profile uses the Minecraft 1.8.9 source branch with no optional mod defines.

| Stage | What Quartz runs |
| --- | --- |
| `gbuffers_terrain`, `gbuffers_textured_lit`, `gbuffers_entities`, `gbuffers_hand` | The pack shades Quartz geometry with the live texture atlas, camera and projection. Normals, tangents, lightmap coordinates and material IDs are derived from Quartz meshes. |
| `deferred1` | The pack fills the sky, draws clouds and applies fog. It reads opaque `colortex0`, the opaque depth and the pack's `img/cloud_noise+normal.png`. |
| `gbuffers_water` | Draws actual translucent mesh geometry after `deferred1`. The pack uses its water image, the opaque depth snapshot (`depthtex1`), and previous camera matrices and scene color. Quartz uses QRhi's native hardware depth renderbuffer and two R32F snapshots for shader sampling. The water pass tests the opaque snapshot explicitly and uses fresh hardware depth to order the water surfaces. Transparent color blends over the deferred image; covered pixels can update the post-water depth. |
| `composite2`–`composite7` | Pass 2 reads mipmapped `colortex0`. Passes 2–6 fill and filter the Bloom tiles in alternating `colortex1` textures, preserving uncovered tiles; passes 5 and 6 add to earlier colors. Pass 7 combines Bloom and scene color. |
| `composite8` and `final` | Pass 8 tonemaps `colortex0` and writes untonemapped `colortex4` (`gaux1`) for the next frame. The pack presents `final` before the HUD. Toggling the pack, resizing, and reinitializing the world recreate the history texture. |

Color attachments 0, 1 and 4 use RGBA16F instead of the pack's packed HDR formats. Quartz supports the legacy materials needed by these draws using mesh and block cues, with approximate light, water and environmental state. It does not reproduce Minecraft's light propagation, full entity and block mappings, all draw layers, real weather or dynamic shadows. GPU verification covers an authored pool and generated Overworld coastline and slopes. It compares against Quartz's ordinary renderer; it does not measure pixel parity with OptiFine or Iris.

Keep the native depth renderbuffer and the R32F sampling snapshots separate. On the tested RX 580/RADV setup, a control build that used a D32F texture as the hardware depth attachment accepted draws but exposed far terrain and caves through nearer surfaces. The incorrect values were already present in the opaque R32F readback, before water or fog. A sampled D24S8 texture also failed format support on this driver. The native renderbuffer path avoids both cases.

The shipped options disable dynamic and colored shadows, voxel propagation (`begin.csh`), `composite` and `composite1`, the earlier `deferred` pass, SMAA, the chromatic-aberration pass and depth of field. They do not use the declared 3D cloud noise, SMAA and LUT textures or the Distant Horizons, Voxy and other mod paths. Changing defaults, enabling those stages or using another dimension requires more of the OptiFine ABI. The profile is not a general loader for `shaders.properties`, presets, or ZIP variants.

## Local Minecraft 1.8.9 comparison

The original client JAR stores vanilla effects at `assets/minecraft/shaders/post/*.json`. The local Vineflower output `blr.java` reads named framebuffer targets and ordered passes using `intarget` and `outtarget`. `bls.java` binds their `DiffuseSampler`, optional auxiliary samplers, `InSize`, `OutSize`, `ProjMat`, `Time` and `ScreenSize`. Programs have a second JSON layer at `shaders/program/` describing shaders, attributes, uniform defaults and blending. For example:

- `invert.json` writes `minecraft:main` to `swap` with `InverseAmount=0.8` and blits back.
- `blur.json` uses horizontal and vertical passes with radius 20.
- `phosphor.json` reads an auxiliary `previous` target and writes it back for the next frame.
- `green.json` chains color convolution, bit quantization and scan pincushion.

Quartz does not load those vanilla JSON graphs or their program ABI. Its existing **Super Secret Settings** presets remain scene effects and are available when no OptiFine pack is selected. The submitted flip/invert fixture directly exercises OptiFine-compatible GLSL, so it does not claim vanilla invert parity.

## Rendering verification

```bash
python3 tests/shader-pack-preflight.py /path/to/separate-build
xvfb-run -a tests/shader-pack.sh /path/to/separate-build opengl
xvfb-run -a tests/shader-pack.sh /path/to/separate-build vulkan
```

The preflight test checks stable rejection for authored directory and ZIP layouts in both archive orders and verifies that `qsb` is never called. The rendering tests use a flat world in the live Quartz client, a generated ZIP from the authored flip/invert pack, an authored depth pack selected through Video Settings, and a rejected fixture that requests an unsupported draw buffer. They compare framebuffer pixels with the pack toggled on/off and after resize.

To reproduce the Mellow startup restore on both backends, pass the original archive and an isolated build. The test uses a temporary save and settings directory and checks that the archive hash is unchanged.

```bash
export LC_ALL=C.UTF-8
build=/tmp/quartz-optifine-build-1000
pack="$HOME/下载/Mellow-v3.5.1.zip"
for backend in opengl vulkan; do
    for mode in wet dry; do
        trace="$build/mellow-$backend-$mode-trace"
        mkdir -p "$trace"
        dry=0; if [ "$mode" = dry ]; then dry=1; fi
        QUARTZ_MELLOW_TEST_SAVED=1 QUARTZ_MELLOW_TEST_DRY="$dry" QUARTZ_MELLOW_TRACE="$trace" \
            xvfb-run -a tests/shader-mellow.sh "$build" "$backend" "$pack" "$build/mellow-$backend-$mode"
        python3 tests/shader-mellow-readback.py "$trace" "$backend" "$mode"
    done
    xvfb-run -a bash tests/shader-load-close.sh "$build" "$backend" "$pack" "$build/mellow-close"
done
```

The render script checks that distinct loading animation phases were painted before activation, screenshots differ from the ordinary scene, and toggling, resizing and camera movement work. Set `QUARTZ_MELLOW_TEST_BAD_IMPORT=1` on the saved-pack run to validate that an invalid replacement fails in the compiler and the pack continues to render. The optional trace captures GPU attachments directly; the NumPy check verifies depth orientation, water occlusion, Bloom addition and unwritten tiles, plus history reset, retrieval and update. Give the Vulkan readback check the OpenGL trace directory as a fourth argument to compare opaque geometry depth. The close test holds the compiler child open and verifies that closing Quartz reaps it promptly. Xvfb can select software OpenGL; inspect each client log for the device. For hardware OpenGL, run the render script on a dedicated accelerated X11 or nested Xwayland display.

For a 1920×1080 occlusion regression in generated terrain, run the following on a dedicated 1920×1080 display. For hardware OpenGL, use an accelerated X11 or nested Xwayland display and verify the renderer in `client.log`. The Vulkan command can also run under `xvfb-run -a -s '-screen 0 1920x1080x24'`; the client log identifies the Vulkan device independently of the X server.

```bash
backend=vulkan # or opengl
out=/path/to/fresh-captures
for scene in coast slope beach; do
    for mode in mellow reference; do
        bash tests/shader-mellow-overworld.sh "$build" "$backend" "$pack" \
            "$out/$scene-$mode" "$scene" "$mode"
    done
    python3 tests/shader-mellow-overworld-readback.py \
        "$out/$scene-mellow" "$out/$scene-reference" --require-water
done
```

The Mellow run uses the untouched ZIP. The reference run uses a pass-through post shader to read Quartz's own scene color and depth and also takes a screenshot with the shader turned off. The test requests each attachment capture after all meshes in view distance have been uploaded, including after movement and toggle. It compares opaque visibility at the same pose, after normalizing Quartz's ordinary world depth range, and verifies that translucent draws do not increase the existing depth. The color map marks water whose color and depth changed in blue, nearer differences in yellow, farther differences in red and missing opaque geometry or farther translucent depth in magenta. Small differences around foliage or depth edges are tolerated. Use `QUARTZ_TRACE_DISTANCE` and `QUARTZ_TRACE_FOV` to repeat at other view settings; for an existing normal world, use the `saved` scenario and set `QUARTZ_TRACE_SAVE` to its `world.json`. The harness reads it into a temporary save and does not edit the original.
