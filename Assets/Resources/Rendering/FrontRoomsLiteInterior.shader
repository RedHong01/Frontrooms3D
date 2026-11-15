// FrontRooms/LiteInterior (game visual, stream_feedback 2026-11-12): the vision lite of a door that never opens, with a room behind
// it. Red, 2026-11-12 18:18:31: the Run room's doors a player cannot enter give the stream away (his words: these fake doors give it
// all away); its square window showed a flat pale panel (the dead lite: Glass_WiredDark's dust film lit by the strips over the Level 0 cube). A door that never
// opens may show a room that is not modelled, as shipped games do behind windows nobody can reach (interior mapping, J. van Dongen
// 2008; Marvel's Spider-Man's interiors, Unreal's InteriorCubemap): the eye's ray through the pane runs on into a box (the room) and
// reads a picture of a real room rendered from its centre (six faces in one atlas, rendered in a clone from our own kits by
// FrontRoomsLiteInteriorBake, never shipped as geometry), so the room's walls, floor and the panels on its back wall move with
// parallax as the player walks by, behind the 1/4 in wired glass (the wire 6.8 mm in front of the room and metres in front of its
// far wall: the strongest depth cue a lite can give).
// The room is dark behind its door. Its light is the corridor's coming in through the lite: the atlas holds the room lit that way at
// the corridor's full level (the strips' patch on its floor, a weak bounce), and the pane scales it by the light falling on its own
// corridor face now (the lamps' diffuse irradiance there over _LightRef, the same at the bake), so the room goes dark with the
// corridor's lamps and comes up with its strike. The pane keeps a glass's reflection (the probe, F0 _PaneF0) and the strips'
// specular highlights; the wire takes the corridor's light; a faint film of dust, never the old milky panel.
// Space: the leaf kit's (root on the hinge axis, +Z hinge to latch, +X the S face toward the player, the room on -X), reached from
// the renderer's object space by _KitFromObject, given per renderer by FrontRoomsLiteInterior.Apply (a MaterialPropertyBlock): the
// kit's LOD meshes may carry their own transforms under the kit's root, and the matrix between them never changes, so the room
// stays right however the leaf moves (the stream re-parents its vignettes and rebases; a tried leaf rattles). Opaque (the pane is the last surface a ray meets), no shadow caster (the glass never cast one).
// LOD cross-fade as the glass (the leaf kit's LODs fade). WebGL keeps today's dark lite (FrontRoomsRunDress.DoorsToday, rule 5).
Shader "FrontRooms/LiteInterior"
{
    Properties
    {
        [NoScaleOffset] _InteriorAtlas ("Interior atlas (3 x 2 faces: +X -X +Y / -Y +Z -Z)", 2D) = "black" {}
        _AtlasGutter ("Face gutter (fraction of a face cell)", Float) = 0.015625
        _InteriorScale ("Interior exposure", Float) = 1
        _InteriorTint ("Glass transmission tint", Color) = (0.86, 0.9, 0.87, 1)
        _RoomMin ("Room min (kit space, m)", Vector) = (-2.3, 0, -0.9, 0)
        _RoomMax ("Room max (kit space, m)", Vector) = (0, 2.75, 1.9, 0)
        _RoomCentre ("Capture point (kit space, m)", Vector) = (-1.15, 1.375, 0.5, 0)
        _LightRef ("Corridor irradiance at the bake", Float) = 1
        _LightFloor ("Interior floor level", Float) = 0.02
        _LightCeil ("Interior factor cap", Float) = 1.6
        _WireColor ("Wire colour", Color) = (0.247, 0.247, 0.242, 1)
        _WirePitch ("Wire pitch (m)", Float) = 0.0125
        _WireWidth ("Wire width (m)", Float) = 0.00046
        _WireAngle ("Wire angle (deg)", Float) = 45
        _WireSoftPx ("Wire filter (px)", Float) = 1
        _PaneF0 ("Pane F0", Float) = 0.06
        _Smoothness ("Pane smoothness", Range(0, 1)) = 0.93
        _Dust ("Dust film", Range(0, 1)) = 0.12
        _DustColor ("Dust colour", Color) = (0.62, 0.6, 0.56, 1)
    }

    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" "Queue" = "Geometry" }
        LOD 300

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

        CBUFFER_START(UnityPerMaterial)
            float _AtlasGutter;
            half _InteriorScale;
            half4 _InteriorTint;
            float4 _RoomMin;
            float4 _RoomMax;
            float4 _RoomCentre;
            half _LightRef;
            half _LightFloor;
            half _LightCeil;
            half4 _WireColor;
            float _WirePitch;
            float _WireWidth;
            float _WireAngle;
            float _WireSoftPx;
            half _PaneF0;
            half _Smoothness;
            half _Dust;
            half4 _DustColor;
        CBUFFER_END

        // Per renderer (FrontRoomsLiteInterior.Apply): the renderer's object space -> the leaf kit's space (constant).
        float4x4 _KitFromObject;
        ENDHLSL

        Pass
        {
            Name "ForwardLit"
            Tags { "LightMode" = "UniversalForward" }
            ZWrite On
            Cull Back

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag
            #pragma multi_compile _ _ADDITIONAL_LIGHTS_VERTEX _ADDITIONAL_LIGHTS
            #pragma multi_compile _ _CLUSTER_LIGHT_LOOP
            #pragma multi_compile_fragment _ _REFLECTION_PROBE_BLENDING
            #pragma multi_compile_fragment _ _REFLECTION_PROBE_BOX_PROJECTION
            #pragma multi_compile_fragment _ _REFLECTION_PROBE_ATLAS
            #pragma multi_compile_fragment _ LOD_FADE_CROSSFADE
            #include_with_pragmas "Packages/com.unity.render-pipelines.universal/ShaderLibrary/RenderingLayers.hlsl"
            #include_with_pragmas "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Fog.hlsl"
            #pragma multi_compile_instancing

            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/LODCrossFade.hlsl"

            TEXTURE2D(_InteriorAtlas);
            SAMPLER(sampler_InteriorAtlas);

            struct Attributes
            {
                float4 positionOS : POSITION;
                float3 normalOS : NORMAL;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            struct Varyings
            {
                float4 positionCS : SV_POSITION;
                float3 positionWS : TEXCOORD0;
                float3 normalWS : TEXCOORD1;
                half fogFactor : TEXCOORD2;
                UNITY_VERTEX_INPUT_INSTANCE_ID
                UNITY_VERTEX_OUTPUT_STEREO
            };

            Varyings Vert(Attributes v)
            {
                Varyings o = (Varyings)0;
                UNITY_SETUP_INSTANCE_ID(v);
                UNITY_TRANSFER_INSTANCE_ID(v, o);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                VertexPositionInputs p = GetVertexPositionInputs(v.positionOS.xyz);
                o.positionCS = p.positionCS;
                o.positionWS = p.positionWS;
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                o.fogFactor = ComputeFogFactor(p.positionCS.z);
                return o;
            }

            // The face a direction leaves the capture point through, and where (the bake's cameras: forward f, up u, right
            // cross(u, f) as Unity's LookRotation; each face rendered over 90 deg plus the gutter).
            float2 FaceUV(float3 d, out float2 cell)
            {
                float3 a = abs(d);
                float3 f, u;
                if (a.x >= a.y && a.x >= a.z)
                {
                    f = float3(sign(d.x), 0, 0); u = float3(0, 1, 0);
                    cell = d.x > 0 ? float2(0, 1) : float2(1, 1);
                }
                else if (a.y >= a.z)
                {
                    f = float3(0, sign(d.y), 0); u = d.y > 0 ? float3(0, 0, -1) : float3(0, 0, 1);
                    cell = d.y > 0 ? float2(2, 1) : float2(0, 0);
                }
                else
                {
                    f = float3(0, 0, sign(d.z)); u = float3(0, 1, 0);
                    cell = d.z > 0 ? float2(1, 0) : float2(2, 0);
                }
                float3 r = cross(u, f);
                float df = max(dot(d, f), 1e-5);
                return float2(dot(d, r), dot(d, u)) / df;   // -1..1 over the 90 degrees
            }

            half3 SampleInterior(float3 d, float lod)
            {
                float2 cell;
                float2 q = FaceUV(d, cell) * 0.5 + 0.5;
                float g = _AtlasGutter;
                float2 inCell = g + saturate(q) * (1.0 - 2.0 * g);
                float2 uv = (cell + inCell) / float2(3.0, 2.0);
                return SAMPLE_TEXTURE2D_LOD(_InteriorAtlas, sampler_InteriorAtlas, uv, lod).rgb;
            }

            // The glass's wire mesh (the door glass's own formula, FrontRooms/Glass WireCoverage): two families of parallel wires,
            // box-filtered over the pixel footprint, in pane metres on the kit's face (y up, z along).
            float WireStripeI(float x, float p, float w)
            {
                float c = floor(x / p);
                return c * w + min(x - c * p, w);
            }

            float WireStripe(float x, float p, float w, float f)
            {
                f = max(f, 1e-7);
                return saturate((WireStripeI(x + 0.5 * f, p, w) - WireStripeI(x - 0.5 * f, p, w)) / f);
            }

            half WireCoverage(float2 q)
            {
                float a = radians(_WireAngle);
                float ca = cos(a), sa = sin(a);
                float x1 = ca * q.x + sa * q.y;
                float x2 = -sa * q.x + ca * q.y;
                float soft = max(_WireSoftPx, 1.0);
                float p = max(_WirePitch, 1e-4);
                float w = clamp(_WireWidth, 1e-6, p);
                float c1 = WireStripe(x1, p, w, fwidth(x1) * soft);
                float c2 = WireStripe(x2, p, w, fwidth(x2) * soft);
                return (half)(1.0 - (1.0 - c1) * (1.0 - c2));
            }

            float Hash21(float2 p)
            {
                p = frac(p * float2(123.34, 456.21));
                p += dot(p, p + 45.32);
                return frac(p.x * p.y);
            }

            float ValueNoise(float2 p)
            {
                float2 i = floor(p), f = frac(p);
                float2 u = f * f * (3.0 - 2.0 * f);
                float a = Hash21(i), b = Hash21(i + float2(1, 0)), c = Hash21(i + float2(0, 1)), d = Hash21(i + float2(1, 1));
                return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
            }

            void Frag(Varyings input, out half4 outColor : SV_Target0
            #ifdef _WRITE_RENDERING_LAYERS
                , out uint outRenderingLayers : SV_Target1
            #endif
            )
            {
                UNITY_SETUP_INSTANCE_ID(input);
                UNITY_SETUP_STEREO_EYE_INDEX_POST_VERTEX(input);
            #ifdef LOD_FADE_CROSSFADE
                LODFadeCrossFade(input.positionCS);
            #endif
                float3 positionWS = input.positionWS;
                half3 n = (half3)normalize(input.normalWS);
                float3 viewWS = normalize(GetWorldSpaceViewDir(positionWS));
                float2 screenUV = GetNormalizedScreenSpaceUV(input.positionCS);

                // --- the corridor's light on the pane (diffuse irradiance on its face; also what lights the wire and the dust)
                half3 diffuse = SampleSH(n);
                half3 spec = 0;
                float roughness = max(1e-3, (1.0 - _Smoothness) * (1.0 - _Smoothness));
                float r2 = roughness * roughness;
                Light mainLight = GetMainLight();
                {
                    half ndl = saturate(dot(n, mainLight.direction));
                    half3 rad = mainLight.color * (mainLight.distanceAttenuation * ndl);
                    diffuse += rad;
                    float3 h = SafeNormalize(mainLight.direction + viewWS);
                    float nh = saturate(dot(n, h)), lh = saturate(dot(mainLight.direction, h));
                    float dd = nh * nh * (r2 - 1.0) + 1.00001;
                    spec += rad * (r2 / ((dd * dd) * max(0.1, lh * lh) * (roughness * 4.0 + 2.0)));
                }
            #if defined(_ADDITIONAL_LIGHTS)
                InputData inputData = (InputData)0;
                inputData.positionWS = positionWS;
                inputData.normalWS = n;
                inputData.viewDirectionWS = viewWS;
                inputData.normalizedScreenSpaceUV = screenUV;
                uint pixelLightCount = GetAdditionalLightsCount();
                #if USE_CLUSTER_LIGHT_LOOP
                [loop] for (uint lightIndex = 0; lightIndex < min(URP_FP_DIRECTIONAL_LIGHTS_COUNT, MAX_VISIBLE_LIGHTS); lightIndex++)
                {
                    Light dl = GetAdditionalLight(lightIndex, positionWS);
                    half ndl = saturate(dot(n, dl.direction));
                    half3 rad = dl.color * (dl.distanceAttenuation * ndl);
                    diffuse += rad;
                    float3 h = SafeNormalize(dl.direction + viewWS);
                    float nh = saturate(dot(n, h)), lh = saturate(dot(dl.direction, h));
                    float dd = nh * nh * (r2 - 1.0) + 1.00001;
                    spec += rad * (r2 / ((dd * dd) * max(0.1, lh * lh) * (roughness * 4.0 + 2.0)));
                }
                #endif
                LIGHT_LOOP_BEGIN(pixelLightCount)
                    Light l = GetAdditionalLight(lightIndex, positionWS);
                    half ndl = saturate(dot(n, l.direction));
                    half3 rad = l.color * (l.distanceAttenuation * ndl);
                    diffuse += rad;
                    float3 h = SafeNormalize(l.direction + viewWS);
                    float nh = saturate(dot(n, h)), lh = saturate(dot(l.direction, h));
                    float dd = nh * nh * (r2 - 1.0) + 1.00001;
                    spec += rad * (r2 / ((dd * dd) * max(0.1, lh * lh) * (roughness * 4.0 + 2.0)));
                LIGHT_LOOP_END
            #endif

                // --- the room behind: the eye's ray through the pane, on into the box, in the kit's space
                float3 posKit = mul(_KitFromObject, float4(TransformWorldToObject(positionWS), 1.0)).xyz;
                float3 camKit = mul(_KitFromObject, float4(TransformWorldToObject(GetCameraPositionWS()), 1.0)).xyz;
                float3 ray = posKit - camKit;
                float3 dir = normalize(ray);
                float3 safe = dir;
                safe.x = abs(dir.x) < 1e-5 ? 1e-5 : dir.x;
                safe.y = abs(dir.y) < 1e-5 ? 1e-5 : dir.y;
                safe.z = abs(dir.z) < 1e-5 ? 1e-5 : dir.z;
                float3 tA = (_RoomMin.xyz - posKit) / safe;
                float3 tB = (_RoomMax.xyz - posKit) / safe;
                float3 tFar = max(tA, tB);
                float t = max(0.0, min(min(tFar.x, tFar.y), tFar.z));
                float3 hit = posKit + dir * t;
                float3 d = hit - _RoomCentre.xyz;
                // the atlas level from the footprint of a pixel on the room's surface (the faces carry an 8 px gutter: up to level 3)
                float faceTexels = 512.0 * (1.0 - 2.0 * _AtlasGutter);
                float texel = 2.0 * max(length(d), 0.05) / faceTexels;
                float lod = clamp(log2(max(length(fwidth(hit)) / texel, 1.0)), 0.0, 3.0);
                half lightNow = clamp(Luminance(diffuse) / max(_LightRef, 1e-3h), _LightFloor, _LightCeil);
                half3 room = SampleInterior(d, lod) * (_InteriorScale * lightNow) * _InteriorTint.rgb;
                // A ray going out of the room (the eye behind the wall) never happens for a door in a wall; show the dark pane.
                room *= (half)step(dir.x, 0.0);

                // --- the pane: reflection (probe + highlights), the wire, a faint dust film
                half nv = saturate(dot(n, viewWS));
                half fres = _PaneF0 + (1.0h - _PaneF0) * pow(1.0h - nv, 5.0h);
                half3 env = GlossyEnvironmentReflection(reflect(-viewWS, n), positionWS, (half)(1.0 - _Smoothness), 1.0h, screenUV);
                half wire = WireCoverage(posKit.zy);
                half dustN = (half)ValueNoise(posKit.zy * 38.0) * 0.6h + (half)ValueNoise(posKit.zy * 9.0) * 0.4h;
                half dust = _Dust * saturate(dustN * 1.4h - 0.2h);
                half3 wireColor = _WireColor.rgb * diffuse + env * 0.08h;
                half3 color = room * (1.0h - fres) * (1.0h - dust * 0.5h);
                color += env * fres + spec * _PaneF0 * 8.0h;
                color += _DustColor.rgb * diffuse * (dust * 0.06h);
                color = lerp(color, wireColor, wire);
                color = MixFog(color, input.fogFactor);
                outColor = half4(color, 1.0h);
            #ifdef _WRITE_RENDERING_LAYERS
                outRenderingLayers = EncodeMeshRenderingLayer();
            #endif
            }
            ENDHLSL
        }

        Pass
        {
            Name "DepthOnly"
            Tags { "LightMode" = "DepthOnly" }
            ZWrite On
            ColorMask R
            Cull Back

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex DepthVert
            #pragma fragment DepthFrag
            #pragma multi_compile_instancing
            #pragma multi_compile_fragment _ LOD_FADE_CROSSFADE
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/LODCrossFade.hlsl"

            struct A { float4 positionOS : POSITION; UNITY_VERTEX_INPUT_INSTANCE_ID };
            struct V { float4 positionCS : SV_POSITION; UNITY_VERTEX_INPUT_INSTANCE_ID UNITY_VERTEX_OUTPUT_STEREO };

            V DepthVert(A v)
            {
                V o = (V)0;
                UNITY_SETUP_INSTANCE_ID(v);
                UNITY_TRANSFER_INSTANCE_ID(v, o);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                o.positionCS = TransformObjectToHClip(v.positionOS.xyz);
                return o;
            }

            half DepthFrag(V i) : SV_TARGET
            {
                UNITY_SETUP_INSTANCE_ID(i);
                UNITY_SETUP_STEREO_EYE_INDEX_POST_VERTEX(i);
            #ifdef LOD_FADE_CROSSFADE
                LODFadeCrossFade(i.positionCS);
            #endif
                return i.positionCS.z;
            }
            ENDHLSL
        }

        Pass
        {
            Name "DepthNormals"
            Tags { "LightMode" = "DepthNormals" }
            ZWrite On
            Cull Back

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex NormalsVert
            #pragma fragment NormalsFrag
            #pragma multi_compile_instancing
            #pragma multi_compile_fragment _ LOD_FADE_CROSSFADE
            #include_with_pragmas "Packages/com.unity.render-pipelines.universal/ShaderLibrary/RenderingLayers.hlsl"
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/LODCrossFade.hlsl"

            struct A { float4 positionOS : POSITION; float3 normalOS : NORMAL; UNITY_VERTEX_INPUT_INSTANCE_ID };
            struct V { float4 positionCS : SV_POSITION; float3 normalWS : TEXCOORD0; UNITY_VERTEX_INPUT_INSTANCE_ID UNITY_VERTEX_OUTPUT_STEREO };

            V NormalsVert(A v)
            {
                V o = (V)0;
                UNITY_SETUP_INSTANCE_ID(v);
                UNITY_TRANSFER_INSTANCE_ID(v, o);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                o.positionCS = TransformObjectToHClip(v.positionOS.xyz);
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                return o;
            }

            void NormalsFrag(V i, out half4 outNormalWS : SV_Target0
            #ifdef _WRITE_RENDERING_LAYERS
                , out uint outRenderingLayers : SV_Target1
            #endif
            )
            {
                UNITY_SETUP_INSTANCE_ID(i);
                UNITY_SETUP_STEREO_EYE_INDEX_POST_VERTEX(i);
            #ifdef LOD_FADE_CROSSFADE
                LODFadeCrossFade(i.positionCS);
            #endif
                outNormalWS = half4(NormalizeNormalPerPixel(i.normalWS), 0.0);
            #ifdef _WRITE_RENDERING_LAYERS
                outRenderingLayers = EncodeMeshRenderingLayer();
            #endif
            }
            ENDHLSL
        }
    }
    FallBack Off
}
