"""Generate the RANK8 night-rodeo PBR materials into /Game/Materials.

Run headless (see run_asset_gen.sh). Idempotent: deletes and recreates each asset.
Every wiring call asserts, so the commandlet fails loudly on any API drift.
"""
import unreal

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
PKG = "/Game/Materials"


def enum_val(enum_cls, *names):
    for n in names:
        if hasattr(enum_cls, n):
            return getattr(enum_cls, n)
    raise RuntimeError(f"{enum_cls}: none of {names} found; have {dir(enum_cls)}")


MP = unreal.MaterialProperty
BLEND_TRANSLUCENT = enum_val(unreal.BlendMode, "BLEND_TRANSLUCENT")
MSM_DEFAULT_LIT = enum_val(unreal.MaterialShadingModel, "MSM_DEFAULT_LIT")
MSM_UNLIT = enum_val(unreal.MaterialShadingModel, "MSM_UNLIT")
TLM_SURFACE_PPL = enum_val(unreal.TranslucencyLightingMode,
                           "TLM_SURFACE_PER_PIXEL_LIGHTING", "TLM_SURFACE_PER_PIXEL", "TLM_SURFACE")
NOISE_FAST = enum_val(unreal.NoiseFunction,
                      "NOISEFUNCTION_GRADIENT_TEX3D", "NOISEFUNCTION_GRADIENTTEX3D")


def make_asset(name, cls, factory):
    path = f"{PKG}/{name}"
    if eal.does_asset_exist(path):
        assert eal.delete_asset(path), f"delete {path}"
    asset = at.create_asset(name, PKG, cls, factory)
    assert asset, f"create {path}"
    return asset


def make_material(name):
    return make_asset(name, unreal.Material, unreal.MaterialFactoryNew())


def expr(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    assert e, f"expression {cls}"
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def prop(e, mp, out=""):
    assert mel.connect_material_property(e, out, mp), f"property {mp}"


def conn(a, b, pin, out=""):
    assert mel.connect_material_expressions(a, out, b, pin), f"connect -> {pin}"


def vec(mat, name, r, g, b, x, y):
    return expr(mat, unreal.MaterialExpressionVectorParameter, x, y,
                parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1.0))


def scl(mat, name, v, x, y):
    return expr(mat, unreal.MaterialExpressionScalarParameter, x, y,
                parameter_name=name, default_value=v)


def const(mat, v, x, y):
    return expr(mat, unreal.MaterialExpressionConstant, x, y, r=v)


def lerp(mat, x, y):
    return expr(mat, unreal.MaterialExpressionLinearInterpolate, x, y)


def mult(mat, x, y):
    return expr(mat, unreal.MaterialExpressionMultiply, x, y)


def finish(mat):
    errors = mel.recompile_material(mat)
    assert not errors, f"{mat.get_name()}: {errors}"
    print(f"[gen] {mat.get_name()} compiled OK")


def build_surface():
    mat = make_material("M_R8_Surface")
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    prop(vec(mat, "Color", 0.5, 0.5, 0.5, -400, 0), MP.MP_BASE_COLOR)
    prop(scl(mat, "Roughness", 0.8, -400, 120), MP.MP_ROUGHNESS)
    prop(scl(mat, "Metallic", 0.0, -400, 240), MP.MP_METALLIC)
    em = vec(mat, "EmissiveColor", 0.0, 0.0, 0.0, -400, 360)
    st = scl(mat, "EmissiveStrength", 0.0, -400, 480)
    m = mult(mat, -150, 400)
    conn(em, m, "A")
    conn(st, m, "B")
    prop(m, MP.MP_EMISSIVE_COLOR)
    finish(mat)
    return mat


def build_dirt():
    mat = make_material("M_R8_Dirt")
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -800, 0)
    ns = scl(mat, "NoiseScale", 0.02, -800, 160)
    pos = mult(mat, -600, 0)
    conn(wp, pos, "A")
    conn(ns, pos, "B")
    noise = expr(mat, unreal.MaterialExpressionNoise, -420, 0,
                 scale=1.0, quality=1, levels=3, noise_function=NOISE_FAST,
                 output_min=0.0, output_max=1.0)
    conn(pos, noise, "World Position")
    ca = vec(mat, "ColorA", 0.32, 0.22, 0.13, -420, 220)
    cb = vec(mat, "ColorB", 0.45, 0.33, 0.20, -420, 340)
    lc = lerp(mat, -180, 60)
    conn(ca, lc, "A")
    conn(cb, lc, "B")
    conn(noise, lc, "Alpha")
    prop(lc, MP.MP_BASE_COLOR)
    rmin = scl(mat, "RoughnessMin", 0.75, -420, 480)
    rmax = scl(mat, "RoughnessMax", 0.95, -420, 600)
    lr = lerp(mat, -180, 480)
    conn(rmin, lr, "A")
    conn(rmax, lr, "B")
    conn(noise, lr, "Alpha")
    prop(lr, MP.MP_ROUGHNESS)
    finish(mat)
    return mat
def build_dust():
    mat = make_material("M_R8_Dust")
    mat.set_editor_property("blend_mode", BLEND_TRANSLUCENT)
    # Unlit: per-pixel-lit translucency on big haze spheres tanks the GPU.
    mat.set_editor_property("shading_model", MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    fres = expr(mat, unreal.MaterialExpressionFresnel, -800, 0,
                exponent=2.0, base_reflect_fraction=0.04)
    one = const(mat, 1.0, -800, 160)
    zero = const(mat, 0.0, -800, 240)
    inv = lerp(mat, -560, 0)
    conn(one, inv, "A")
    conn(zero, inv, "B")
    conn(fres, inv, "Alpha")
    df = expr(mat, unreal.MaterialExpressionDepthFade, -380, 0, fade_distance_default=40.0)
    conn(inv, df, "Opacity")
    tc = expr(mat, unreal.MaterialExpressionTextureCoordinate, -800, 400,
              u_tiling=2.0, v_tiling=2.0)
    wisp = expr(mat, unreal.MaterialExpressionNoise, -560, 400,
                scale=8.0, quality=1, levels=2, noise_function=NOISE_FAST,
                output_min=0.55, output_max=1.0)
    conn(tc, wisp, "World Position")
    m1 = mult(mat, -200, 100)
    conn(df, m1, "A")
    conn(wisp, m1, "B")
    op = scl(mat, "Opacity", 0.35, -200, 300)
    m2 = mult(mat, -40, 150)
    conn(m1, m2, "A")
    conn(op, m2, "B")
    prop(m2, MP.MP_OPACITY)
    col = vec(mat, "Color", 0.62, 0.52, 0.40, -400, -150)
    bright = scl(mat, "Brightness", 5.0, -400, -40)
    glow = mult(mat, -180, -100)
    conn(col, glow, "A")
    conn(bright, glow, "B")
    prop(glow, MP.MP_EMISSIVE_COLOR)
    finish(mat)
    return mat


def build_emissive():
    mat = make_material("M_R8_Emissive")
    mat.set_editor_property("shading_model", MSM_UNLIT)
    em = vec(mat, "EmissiveColor", 1.0, 0.85, 0.6, -400, 0)
    st = scl(mat, "Strength", 4.0, -400, 140)
    m = mult(mat, -160, 40)
    conn(em, m, "A")
    conn(st, m, "B")
    prop(m, MP.MP_EMISSIVE_COLOR)
    finish(mat)
    return mat


def build_crowd():
    mat = make_material("M_R8_Crowd")
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    rnd = expr(mat, unreal.MaterialExpressionPerInstanceRandom, -600, 0)
    ca = vec(mat, "ColorA", 0.25, 0.25, 0.35, -600, 140)
    cb = vec(mat, "ColorB", 0.60, 0.35, 0.25, -600, 280)
    lc = lerp(mat, -320, 60)
    conn(ca, lc, "A")
    conn(cb, lc, "B")
    conn(rnd, lc, "Alpha")
    prop(lc, MP.MP_BASE_COLOR)
    prop(const(mat, 0.9, -320, 300), MP.MP_ROUGHNESS)
    finish(mat)
    return mat


def build_scoreboard_text():
    mat = make_material("M_R8_ScoreboardText")
    mat.set_editor_property("blend_mode", BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", MSM_UNLIT)
    font_param = expr(mat, unreal.MaterialExpressionFontSampleParameter, -600, 0,
                      parameter_name="Font",
                      font=unreal.load_asset("/Engine/EngineFonts/RobotoDistanceField"))
    vcol = expr(mat, unreal.MaterialExpressionVertexColor, -600, 200)
    strength = scl(mat, "Glow", 8.0, -600, 360)
    rgb = mult(mat, -360, 0)
    conn(font_param, rgb, "A")
    conn(vcol, rgb, "B")
    glow = mult(mat, -180, 0)
    conn(rgb, glow, "A")
    conn(strength, glow, "B")
    prop(glow, MP.MP_EMISSIVE_COLOR)
    # Distance-field alpha: sharpen coverage around the 0.5 edge.
    cover = expr(mat, unreal.MaterialExpressionSmoothStep, -360, 220,
                 const_min=0.4, const_max=0.6)
    conn(font_param, cover, "Value", out="A")
    prop(cover, MP.MP_OPACITY)
    finish(mat)
    return mat


def make_mic(name, parent, vectors, scalars):
    inst = make_asset(name, unreal.MaterialInstanceConstant,
                      unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(inst, parent)
    # NOTE: the library's scalar/vector setters always return False (engine bug);
    # they still apply the value, so do not assert on the return.
    for k, (r, g, b) in vectors.items():
        mel.set_material_instance_vector_parameter_value(
            inst, k, unreal.LinearColor(r, g, b, 1.0))
    for k, v in scalars.items():
        mel.set_material_instance_scalar_parameter_value(inst, k, v)
    mel.update_material_instance(inst)
    print(f"[gen] {name} (MIC of {parent.get_name()}) OK")
    return inst


def main():
    surface = build_surface()
    dirt = build_dirt()
    build_dust()
    build_emissive()
    build_crowd()
    build_scoreboard_text()
    make_mic("M_R8_Steel", surface, {"Color": (0.55, 0.56, 0.58)},
             {"Metallic": 0.85, "Roughness": 0.35})
    make_mic("M_R8_Wood", surface, {"Color": (0.36, 0.24, 0.13)}, {"Roughness": 0.72})
    make_mic("M_R8_Fabric", surface, {"Color": (0.50, 0.15, 0.10)}, {"Roughness": 0.95})
    make_mic("M_R8_Hide", dirt,
             {"ColorA": (0.30, 0.16, 0.07), "ColorB": (0.42, 0.24, 0.11)},
             {"RoughnessMin": 0.55, "RoughnessMax": 0.75, "NoiseScale": 0.05})
    assert eal.save_directory(PKG, only_if_is_dirty=False, recursive=True), "save"
    print("[gen] all materials saved: " + str(eal.list_assets(PKG, recursive=True)))


main()