/* What the renderer knows of the game (affogato/runtime/nvn_vk_game_fx.h explains each and has the defaults).
 *
 * Bayonetta Origins: Cereza and the Lost Demon (PRJ_041):
 *   - FX_GRAIN (tonemap + film grain): shader2.dat / filtershadertonemap.pso (1,936 bytes)
 *     The game's sole tonemap stage: reads the 1600x900 R11G11B10F HDR scene buffer (u0), 256x16 color grading LUT (u1),
 *     200x112 R11G11B10F bloom (u2) and exposure SSBO (s5[0]), applies the Uchimura curve (c4[16..23]), film grain (c4[13]),
 *     sRGB encoding, LUT grading, and gamma/tint (c4[3..4]), and writes into a 1600x900 R11G11B10F target consumed by FXAA.
 *   - FX_DOWN (bloom first downsample): shader.dat / filterdownsample.pso (400 bytes)
 *     Reads the finished 1600x900 R11G11B10F HDR scene buffer into the 800x450 bloom pyramid. */
#define game_stage_fx game_stage_fx
static int game_stage_fx(uint64_t h) {
    if (h == 0x291c2d2d12212825ULL) return FX_GRAIN;
    if (h == 0x10e253590a65e8e9ULL) return FX_DOWN;
    return 0;
}
/* An upscaler never draws the scene below the game's own 900p: at a smaller raster than the game's its stored images lose texels. */
#define GAME_RS_FLOOR 1.0f
/* color_depth = 16: the scene is R11G11B10F, and its RGBA8 targets hold packed material data that must stay at 8 bits. */
#define GAME_RT16_SCENE 1
/* The depth pre-pass reads the dither pattern alone, the colour pass with a screen image: both must use the game's pixels (issue 12). */
#define GAME_DITHER_OWN_PIXELS 0
