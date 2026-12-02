# Creates the Unreal version's surface material, /Game/Materials/M_PBD.
# Everything in the village is painted with instances of it. Parameters:
#   Color       the base colour
#   Variation   how much the colour varies across a surface (grass, stone, cobbles)
#   NoiseScale  the size of that variation (bigger = finer)
#   Roughness   0 = glossy (water, ice), 1 = matt
#   Emissive    glow (lamps, windows)
#   Pattern     how strongly stones show (cobbles, walls, roof tiles): 0 = none, 1 = clear mortar lines
#   PatternScale the size of those stones (bigger = smaller stones)
# Run from the repo root (takes a minute):
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\unreal\PawsBeforeDawn\PawsBeforeDawn.uproject" -run=pythonscript -script="<repo>\tools\make-materials.py" -unattended
import unreal

PATH = "/Game/Materials"
NAME = "M_PBD"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary

if eal.does_asset_exist(f"{PATH}/{NAME}"):
    eal.delete_asset(f"{PATH}/{NAME}")
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())


def expr(cls, x, y, **props):
    e = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def scalar(name, value, x, y):
    return expr(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


colour = expr(unreal.MaterialExpressionVectorParameter, -900, -200, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 1))
variation = scalar("Variation", 0.12, -900, 0)
noise_scale = scalar("NoiseScale", 0.02, -900, 100)
roughness = scalar("Roughness", 0.85, -300, 300)
emissive = scalar("Emissive", 0.0, -600, 400)
pattern = scalar("Pattern", 0.0, -900, 600)
pattern_scale = scalar("PatternScale", 0.03, -1200, 600)

# two octaves of noise over world position, so big surfaces look mottled rather than flat
world = expr(unreal.MaterialExpressionWorldPosition, -1200, 150)
pos = expr(unreal.MaterialExpressionMultiply, -1000, 150)
mel.connect_material_expressions(world, "", pos, "A")
mel.connect_material_expressions(noise_scale, "", pos, "B")
n1 = expr(unreal.MaterialExpressionNoise, -800, 150, scale=1.0, levels=3, output_min=-1.0, output_max=1.0, quality=1)
mel.connect_material_expressions(pos, "", n1, "Position")
fine = expr(unreal.MaterialExpressionMultiply, -800, 300, const_b=7.0)
mel.connect_material_expressions(pos, "", fine, "A")
n2 = expr(unreal.MaterialExpressionNoise, -650, 300, scale=1.0, levels=1, output_min=-0.5, output_max=0.5, quality=1)
mel.connect_material_expressions(fine, "", n2, "Position")
both = expr(unreal.MaterialExpressionAdd, -500, 200)
mel.connect_material_expressions(n1, "", both, "A")
mel.connect_material_expressions(n2, "", both, "B")
amount = expr(unreal.MaterialExpressionMultiply, -380, 100)
mel.connect_material_expressions(both, "", amount, "A")
mel.connect_material_expressions(variation, "", amount, "B")
one_plus = expr(unreal.MaterialExpressionAdd, -260, 100, const_b=1.0)
mel.connect_material_expressions(amount, "", one_plus, "A")
base = expr(unreal.MaterialExpressionMultiply, -140, -100)
mel.connect_material_expressions(colour, "", base, "A")
mel.connect_material_expressions(one_plus, "", base, "B")

# stones: Voronoi cells over world position, darkened towards their edges like mortar
stone_pos = expr(unreal.MaterialExpressionMultiply, -1000, 600)
mel.connect_material_expressions(world, "", stone_pos, "A")
mel.connect_material_expressions(pattern_scale, "", stone_pos, "B")
cells = expr(unreal.MaterialExpressionNoise, -800, 600, scale=1.0, levels=1, output_min=0.0, output_max=1.0, quality=1,
             noise_function=unreal.NoiseFunction.NOISEFUNCTION_VORONOI_ALU)
mel.connect_material_expressions(stone_pos, "", cells, "Position")
edges = expr(unreal.MaterialExpressionPower, -650, 600, const_exponent=3.0)
mel.connect_material_expressions(cells, "", edges, "Base")
depth = expr(unreal.MaterialExpressionMultiply, -500, 600, const_b=0.55)
mel.connect_material_expressions(edges, "", depth, "A")
amount2 = expr(unreal.MaterialExpressionMultiply, -380, 600)
mel.connect_material_expressions(depth, "", amount2, "A")
mel.connect_material_expressions(pattern, "", amount2, "B")
keep = expr(unreal.MaterialExpressionOneMinus, -260, 600)
mel.connect_material_expressions(amount2, "", keep, "")
stoned = expr(unreal.MaterialExpressionMultiply, -60, 0)
mel.connect_material_expressions(base, "", stoned, "A")
mel.connect_material_expressions(keep, "", stoned, "B")
mel.connect_material_property(stoned, "", unreal.MaterialProperty.MP_BASE_COLOR)

glow = expr(unreal.MaterialExpressionMultiply, -300, 450)
mel.connect_material_expressions(colour, "", glow, "A")
mel.connect_material_expressions(emissive, "", glow, "B")
mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
spec = expr(unreal.MaterialExpressionConstant, -300, 220, r=0.35)
mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

m.set_editor_property("used_with_instanced_static_meshes", True)
mel.recompile_material(m)
eal.save_asset(f"{PATH}/{NAME}")
unreal.log("PBD made material " + f"{PATH}/{NAME}")
