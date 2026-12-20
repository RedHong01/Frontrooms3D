"""L11 depth lens: write the Unity assets into the lamp_square stage (lamp_square, 2026-12-19; v2; v2b: the v2 reviews' fixes).

Run: /usr/bin/python3 make_depth_assets.py <stage files dir>
Writes (fresh GUIDs once, kept in depth_guids.json beside this script):
  Assets/Resources/Rendering/FrontRoomsTrofferLensDepth.shader (+.meta)   the depth pass (two passes: flat out, depth in)
  Assets/Resources/Rendering/FrontRoomsTrofferLensDepth.hlsl (+.meta)     the interior and level-curve functions
  Assets/Resources/Props/Troffer/Textures/Troffer_L11_LensDepth.png (+.meta)  the interior layers (make_depth_tex.py)
  Assets/Resources/Props/Troffer/Textures/Troffer_L11_LensGain.png (+.meta)   the D8 view gain table (sim_l11.py gain)
  Assets/Resources/Props/Troffer/Materials/Troffer_L11_LensDepth.mat (+.meta) the depth material (depth_params.json)
and gives Prefabs/Troffer_L11.prefab's Lens renderer the depth material as its second slot (after Troffer_L11_Lens.mat).
v2: the layer texture is imported without mips (enableMipMap 0), bilinear (filterMode 1), clamped (D1: the shader reads it
at LOD 0; its content is already blurred by the prism scatter, so the level curve always sees true composites); the material
carries _LensFarMM (D2: mm of plate per pixel where the depth light starts and finishes giving way to slot 0's flat map; v2b
16 and 32) and _LensSelfTest 0 (D6: off). v2b D8: the gain table N x N (N read from the PNG, odd and square: the shader's
lookup puts its texel centres at s = -range .. range, so Unity must keep its size: NPOT kept, no mips, maxTextureSize at least
N), linear, bilinear, clamped, uncompressed; the material's _LensGainTable = (N, sim_l11.GAIN_SMAX, sim_l11.GAIN_SCALE, 0) is
the table's shape the shader reads it with (and the clone harness checks against the texture). The flat map
Troffer_L11_Lens_E.png is not written here: rebuild_l11_maps.zsh stages it, its plate painted from the same model (sim_l11.py
paint, D3). LF line endings, ASCII only.
"""
import json
import os
import struct
import sys
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
ST = os.path.abspath(sys.argv[1])
LENS_E_GUID = "7e718813ca9b499a97aedcdd2e012e3c"      # Troffer_L11_Lens_E.png (the Surface pass's emission map)
LENS_MAT_GUID = "b21a2f3e01b84af7b26630776c6a3c12"    # Troffer_L11_Lens.mat (slot 0, unchanged)
FAR_MM = (16.0, 32.0, 0.0, 0.0)                       # _LensFarMM (v2 D2, v2b 16 / 32; sim_l11.FAR_MM)
sys.dont_write_bytecode = True                        # no __pycache__ beside the sources
sys.path.insert(0, HERE)
import sim_l11                                        # noqa: E402  (GAIN_SMAX, GAIN_SCALE: the gain table's range and scale)

gpath = os.path.join(HERE, "depth_guids.json")
G = json.load(open(gpath)) if os.path.exists(gpath) else {}
G0 = dict(G)
for k in ("shader", "hlsl", "tex", "mat", "gain"):
    G.setdefault(k, uuid.uuid4().hex)
if G != G0:                                           # written only when a GUID is new: the kept ones are never rewritten
    tmp = gpath + ".part"
    with open(tmp, "w", newline="\n") as f:
        json.dump(G, f, indent=1)
    os.replace(tmp, gpath)
    if json.load(open(gpath)) != G:                   # the drive drops writes: a lost GUID file would mint new GUIDs next run
        raise SystemExit("make_depth_assets: %s did not read back as written" % gpath)
P = json.load(open(os.path.join(HERE, "depth_params.json")))


def png_size(path):
    """(width, height) from a PNG's IHDR chunk."""
    with open(path, "rb") as f:
        head = f.read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n" or head[12:16] != b"IHDR":
        raise SystemExit("make_depth_assets: %s is not a PNG" % path)
    return struct.unpack(">II", head[16:24])


def write(rel, text, binary=None):
    path = os.path.join(ST, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if binary is not None:
        open(path, "wb").write(binary)
    else:
        assert all(ord(c) < 128 for c in text), rel + " is not ASCII"
        open(path, "w", newline="\n").write(text)


R = "Assets/Resources/Rendering/"
T = "Assets/Resources/Props/Troffer/"
write(R + "FrontRoomsTrofferLensDepth.shader", open(os.path.join(HERE, "FrontRoomsTrofferLensDepth.shader")).read())
write(R + "FrontRoomsTrofferLensDepth.shader.meta", """fileFormatVersion: 2
guid: %s
ShaderImporter:
  externalObjects: {}
  defaultTextures: []
  nonModifiableTextures: []
  userData:
  assetBundleName:
  assetBundleVariant:
""" % G["shader"])
write(R + "FrontRoomsTrofferLensDepth.hlsl", open(os.path.join(HERE, "FrontRoomsTrofferLensDepth.hlsl")).read())
write(R + "FrontRoomsTrofferLensDepth.hlsl.meta", """fileFormatVersion: 2
guid: %s
ShaderIncludeImporter:
  externalObjects: {}
  userData:
  assetBundleName:
  assetBundleVariant:
""" % G["hlsl"])

write(T + "Textures/Troffer_L11_LensDepth.png", None, open(os.path.join(HERE, "Troffer_L11_LensDepth.png"), "rb").read())
plat = ""
for target in ("DefaultTexturePlatform", "Standalone", "VisionOS", "WebGL", "iOS", "Android"):
    plat += """  - serializedVersion: 4
    buildTarget: %s
    maxTextureSize: 256
    resizeAlgorithm: 0
    textureFormat: -1
    textureCompression: 0
    compressionQuality: 50
    crunchedCompression: 0
    allowsAlphaSplitting: 0
    overridden: 0
    ignorePlatformSupport: 0
    androidETC2FallbackOverride: 0
    forceMaximumCompressionQuality_BC6H_BC7: 0
""" % target
write(T + "Textures/Troffer_L11_LensDepth.png.meta", """fileFormatVersion: 2
guid: %s
TextureImporter:
  internalIDToNameTable: []
  externalObjects: {}
  serializedVersion: 13
  mipmaps:
    mipMapMode: 0
    enableMipMap: 0
    sRGBTexture: 1
    linearTexture: 0
    fadeOut: 0
    borderMipMap: 0
    mipMapsPreserveCoverage: 0
    alphaTestReferenceValue: 0.5
    mipMapFadeDistanceStart: 1
    mipMapFadeDistanceEnd: 3
  bumpmap:
    convertToNormalMap: 0
    externalNormalMap: 0
    heightScale: 0.25
    normalMapFilter: 0
    flipGreenChannel: 0
  isReadable: 0
  streamingMipmaps: 0
  streamingMipmapsPriority: 0
  vTOnly: 0
  ignoreMipmapLimit: 0
  grayScaleToAlpha: 0
  generateCubemap: 6
  cubemapConvolution: 0
  seamlessCubemap: 0
  textureFormat: 1
  maxTextureSize: 256
  textureSettings:
    serializedVersion: 2
    filterMode: 1
    aniso: 1
    mipBias: 0
    wrapU: 1
    wrapV: 1
    wrapW: 1
  nPOTScale: 1
  lightmap: 0
  compressionQuality: 50
  spriteMode: 0
  spriteExtrude: 1
  spriteMeshType: 1
  alignment: 0
  spritePivot: {x: 0.5, y: 0.5}
  spritePixelsToUnits: 100
  spriteBorder: {x: 0, y: 0, z: 0, w: 0}
  spriteGenerateFallbackPhysicsShape: 1
  alphaUsage: 1
  alphaIsTransparency: 0
  spriteTessellationMethod: 0
  spriteTessellationDetail: -1
  spriteGeometrySubdivision: -1
  textureType: 0
  textureShape: 1
  singleChannelComponent: 0
  flipbookRows: 1
  flipbookColumns: 1
  maxTextureSizeSet: 0
  compressionQualitySet: 0
  textureFormatSet: 0
  ignorePngGamma: 0
  applyGammaDecoding: 0
  swizzle: 50462976
  cookieLightType: 0
  platformSettings:
%s  spriteSheet:
    serializedVersion: 2
    sprites: []
    outline: []
    customData:
    physicsShape: []
    bones: []
    spriteID:
    internalID: 0
    vertices: []
    indices:
    edges: []
    weights: []
    secondaryTextures: []
    spriteCustomMetadata:
      entries: []
    nameFileIdTable: {}
  mipmapLimitGroupName:
  pSDRemoveMatte: 0
  userData:
  assetBundleName:
  assetBundleVariant:
""" % (G["tex"], plat))

# D8 (v2b): the view gain table (sim_l11.py gain), N x N RGBA8 over the slide: linear, no mips, bilinear, clamp, uncompressed,
# NPOT kept and maxTextureSize at least N (N x N must stay N x N: the shader's lookup puts its texel centres at s = -range ..
# range); the material's _LensGainTable carries N, the range and the scale
GAIN_PNG = os.path.join(HERE, "Troffer_L11_LensGain.png")
GW, GH = png_size(GAIN_PNG)
if GW != GH or GW % 2 != 1 or GW < 3:
    raise SystemExit("make_depth_assets: %s is %d x %d, not an odd square table" % (GAIN_PNG, GW, GH))
GAIN_TABLE = (float(GW), float(sim_l11.GAIN_SMAX), float(sim_l11.GAIN_SCALE), 0.0)
GMAX = 32
while GMAX < GW:
    GMAX *= 2
write(T + "Textures/Troffer_L11_LensGain.png", None, open(GAIN_PNG, "rb").read())
gplat = plat.replace("maxTextureSize: 256", "maxTextureSize: %d" % GMAX)
write(T + "Textures/Troffer_L11_LensGain.png.meta", """fileFormatVersion: 2
guid: %s
TextureImporter:
  internalIDToNameTable: []
  externalObjects: {}
  serializedVersion: 13
  mipmaps:
    mipMapMode: 0
    enableMipMap: 0
    sRGBTexture: 0
    linearTexture: 0
    fadeOut: 0
    borderMipMap: 0
    mipMapsPreserveCoverage: 0
    alphaTestReferenceValue: 0.5
    mipMapFadeDistanceStart: 1
    mipMapFadeDistanceEnd: 3
  bumpmap:
    convertToNormalMap: 0
    externalNormalMap: 0
    heightScale: 0.25
    normalMapFilter: 0
    flipGreenChannel: 0
  isReadable: 0
  streamingMipmaps: 0
  streamingMipmapsPriority: 0
  vTOnly: 0
  ignoreMipmapLimit: 0
  grayScaleToAlpha: 0
  generateCubemap: 6
  cubemapConvolution: 0
  seamlessCubemap: 0
  textureFormat: 1
  maxTextureSize: %d
  textureSettings:
    serializedVersion: 2
    filterMode: 1
    aniso: 1
    mipBias: 0
    wrapU: 1
    wrapV: 1
    wrapW: 1
  nPOTScale: 0
  lightmap: 0
  compressionQuality: 50
  spriteMode: 0
  spriteExtrude: 1
  spriteMeshType: 1
  alignment: 0
  spritePivot: {x: 0.5, y: 0.5}
  spritePixelsToUnits: 100
  spriteBorder: {x: 0, y: 0, z: 0, w: 0}
  spriteGenerateFallbackPhysicsShape: 1
  alphaUsage: 0
  alphaIsTransparency: 0
  spriteTessellationMethod: 0
  spriteTessellationDetail: -1
  spriteGeometrySubdivision: -1
  textureType: 0
  textureShape: 1
  singleChannelComponent: 0
  flipbookRows: 1
  flipbookColumns: 1
  maxTextureSizeSet: 0
  compressionQualitySet: 0
  textureFormatSet: 0
  ignorePngGamma: 0
  applyGammaDecoding: 0
  swizzle: 50462976
  cookieLightType: 0
  platformSettings:
%s  spriteSheet:
    serializedVersion: 2
    sprites: []
    outline: []
    customData:
    physicsShape: []
    bones: []
    spriteID:
    internalID: 0
    vertices: []
    indices:
    edges: []
    weights: []
    secondaryTextures: []
    spriteCustomMetadata:
      entries: []
    nameFileIdTable: {}
  mipmapLimitGroupName:
  pSDRemoveMatte: 0
  userData:
  assetBundleName:
  assetBundleVariant:
""" % (G["gain"], GMAX, gplat))

k = P["knots"]
assert len(k) == 12
fmt = lambda v: ("%.7f" % v).rstrip("0").rstrip(".")
vec = lambda a: "{r: %s, g: %s, b: %s, a: %s}" % tuple(fmt(x) for x in a)
write(T + "Materials/Troffer_L11_LensDepth.mat", """%%YAML 1.1
%%TAG !u! tag:unity3d.com,2011:
--- !u!21 &2100000
Material:
  serializedVersion: 8
  m_ObjectHideFlags: 0
  m_CorrespondingSourceObject: {fileID: 0}
  m_PrefabInstance: {fileID: 0}
  m_PrefabAsset: {fileID: 0}
  m_Name: Troffer_L11_LensDepth
  m_Shader: {fileID: 4800000, guid: %s, type: 3}
  m_Parent: {fileID: 0}
  m_ModifiedSerializedProperties: 0
  m_ValidKeywords: []
  m_InvalidKeywords: []
  m_LightmapFlags: 4
  m_EnableInstancingVariants: 0
  m_DoubleSidedGI: 0
  m_CustomRenderQueue: -1
  stringTagMap: {}
  disabledShaderPasses: []
  m_LockedProperties:
  m_SavedProperties:
    serializedVersion: 3
    m_TexEnvs:
    - _EmissionMap:
        m_Texture: {fileID: 2800000, guid: %s, type: 3}
        m_Scale: {x: 1, y: 1}
        m_Offset: {x: 0, y: 0}
    - _LensDepthMap:
        m_Texture: {fileID: 2800000, guid: %s, type: 3}
        m_Scale: {x: 1, y: 1}
        m_Offset: {x: 0, y: 0}
    - _LensGainMap:
        m_Texture: {fileID: 2800000, guid: %s, type: 3}
        m_Scale: {x: 1, y: 1}
        m_Offset: {x: 0, y: 0}
    m_Ints: []
    m_Floats:
    - _FR_LampDip: 1
    - _LensDepthOn: 1
    - _LensSelfTest: 0
    m_Colors:
    - _EmissionColor: {r: 1.8, g: 1.7181818, b: 1.4727273, a: 1}
    - _LensCurve0: %s
    - _LensCurve1: %s
    - _LensCurve2: %s
    - _LensFarMM: %s
    - _LensGainTable: %s
    - _LensLayerMM: %s
    - _LensPlateMM: %s
    - _LensRegionUV: %s
  m_BuildTextureStacks: []
  m_AllowLocking: 1
""" % (G["shader"], LENS_E_GUID, G["tex"], G["gain"], vec(k[0:4]), vec(k[4:8]), vec(k[8:12]), vec(FAR_MM), vec(GAIN_TABLE),
       vec([P["depth_mid_mm"], P["depth_back_mm"], 2.5, P["mid_albedo"]]), vec([510.0, 524.0, P["domain_mm"], 0.0]),
       vec([0.5 / 1024, 0.5 / 1024, 791.0 / 1024, 1023.0 / 1024])))
write(T + "Materials/Troffer_L11_LensDepth.mat.meta", """fileFormatVersion: 2
guid: %s
NativeFormatImporter:
  externalObjects: {}
  mainObjectFileID: 2100000
  userData:
  assetBundleName:
  assetBundleVariant:
""" % G["mat"])

# the desktop prefab's Lens renderer: Troffer_L11_Lens.mat, then the depth material
pp = os.path.join(ST, T + "Prefabs/Troffer_L11.prefab")
s = open(pp).read()
one = "  m_Materials:\n  - {fileID: 2100000, guid: %s, type: 2}\n" % LENS_MAT_GUID
two = one + "  - {fileID: 2100000, guid: %s, type: 2}\n" % G["mat"]
if two not in s:
    assert s.count(one) == 1, "the Lens renderer's material list was not found once"
    s = s.replace(one, two)
    open(pp, "w", newline="\n").write(s)
print("depth assets written; gain table %d x %d (_LensGainTable %s, maxTextureSize %d); guids %s" % (
    GW, GH, vec(GAIN_TABLE), GMAX, G))
