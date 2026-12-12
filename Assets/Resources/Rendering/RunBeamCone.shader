// Run! B (EMERGENCY POWER): the visible beam of a sealed-beam head, an additive cone
// frustum driven by FrontRoomsRunRig (_Density = the head's level x the rig's density).
// Production version of the look-dev shader (Resources/Lighting in the r8 clone); it lives
// in Resources/Rendering. Same parameters as the room stream's VolumetricBeam (_Color,
// _Density, _DiffuseCoefficient), plus: a view-angle falloff so the cone's silhouette fades,
// an axial falloff from the lens (uv.y = 0 at the lens, 1 at the far cap), and a depth
// fade where the cone meets a wall or the floor, so there are no hard intersection lines.
// Desktop only: the WebGL tier builds no cones (FrontRoomsRunRig).
// A97 item 7 (game visual line, 2026-12-11): the shed look's near-camera fade, behind the local keyword _FR_NEAR_FADE, which
// only the shed look's own material turns on (FrontRoomsShedLook), so its cones never fog the lens of a player walking in under
// the unit. _NearFade: x the fragment's distance to the camera under which it is out (m), y the distance from which it is in
// full, z the camera's margin round the cone's surface inside which the whole cone is out (m; the cone along the object's +Z
// from its origin, radius (w + z) x its x scale at z of its length, as the shed look's mesh is). Without the keyword (every other
// user: the Run! rig, the run end's door beam) the program is this file's code from before the fade, line for line: no extra
// interpolator, no branch. _NearFade stays in Properties and in UnityPerMaterial for every variant (one constant-buffer layout:
// the SRP batcher). multi_compile_local, not shader_feature_local: the shed look makes its material at run time, and a build
// strips the shader_feature variants no material asset uses.
// Measured 12-11 (one cone at a fixed pose, HDR 1920 x 1080, Metal on the Mac): capture run 3, the fade in uniform branches and
// no keyword, changed 14 of 129,987 cone pixels at its default (at most 0.005066); capture run 4, this file: the default variant
// against the code from before the fade 0 of 129,488 cone pixels differ (that code drawn twice: 0; run 3's file against it: 6, at
// most 0.000488), and with the keyword on the fade changes 99,530 of them. Both variants compile for GLES3, WebGPU and Metal.
Shader "FrontRooms/RunB/BeamCone"
{
    Properties
    {
        _Color ("Beam color", Color) = (1, 0.84, 0.64, 1)
        _Density ("Density", Range(0, 1)) = 0.05
        _DiffuseCoefficient ("Diffuse coefficient", Range(0, 1)) = 1
        _Length ("Cone length (m)", Float) = 2.5
        _SoftDepth ("Depth fade (m)", Float) = 0.35
        _Gain ("Gain (density -> added radiance through the post chain)", Float) = 16
        [HideInInspector] _NearFade ("Near-camera fade under _FR_NEAR_FADE (x out under, y full from, z camera margin, w lens radius)", Vector) = (0, 0, 0, 0)
    }
    SubShader
    {
        Tags { "RenderPipeline" = "UniversalPipeline" "Queue" = "Transparent" "RenderType" = "Transparent" "IgnoreProjector" = "True" }
        Blend One One
        Cull Off
        ZWrite Off
        ZTest LEqual

        Pass
        {
            Name "RunBeamCone"
            Tags { "LightMode" = "UniversalForward" }
            HLSLPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #pragma multi_compile_fog
            #pragma multi_compile_instancing
            #pragma multi_compile_local _ _FR_NEAR_FADE
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/DeclareDepthTexture.hlsl"

            CBUFFER_START(UnityPerMaterial)
                half4 _Color;
                half _Density;
                half _DiffuseCoefficient;
                float _Length;
                float _SoftDepth;
                float _Gain;
                float4 _NearFade;
            CBUFFER_END

            struct Attributes { float4 positionOS : POSITION; float3 normalOS : NORMAL; float2 uv : TEXCOORD0; UNITY_VERTEX_INPUT_INSTANCE_ID };
            struct Varyings
            {
                float4 positionCS : SV_POSITION;
                float3 positionWS : TEXCOORD0;
                float3 normalWS : TEXCOORD1;
                float2 uv : TEXCOORD2;
                float4 screenPos : TEXCOORD3;
                half fog : TEXCOORD4;
#if defined(_FR_NEAR_FADE)
                half camFade : TEXCOORD5;
#endif
                UNITY_VERTEX_OUTPUT_STEREO
            };

            Varyings vert(Attributes v)
            {
                Varyings o = (Varyings)0;
                UNITY_SETUP_INSTANCE_ID(v);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                VertexPositionInputs p = GetVertexPositionInputs(v.positionOS.xyz);
                o.positionCS = p.positionCS;
                o.positionWS = p.positionWS;
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                o.uv = v.uv;
                o.screenPos = ComputeScreenPos(p.positionCS);
                o.fog = ComputeFogFactor(p.positionCS.z);
#if defined(_FR_NEAR_FADE)
                // the camera's place against the whole cone (the same for every vertex): out while the camera is inside it or
                // within _NearFade.z of its surface at the nearest point of its axis
                half camFade = 1.0h;
                UNITY_BRANCH
                if (_NearFade.y > 0.0)
                {
                    float4x4 m = GetObjectToWorldMatrix();
                    float3 apex = float3(m._m03, m._m13, m._m23);
                    float3 zc = float3(m._m02, m._m12, m._m22);
                    float3 xc = float3(m._m00, m._m10, m._m20);
                    float len = max(length(zc), 1e-4);
                    float3 axis = zc / len;
                    float wide = length(xc);
                    float3 c = GetCameraPositionWS() - apex;
                    float t = clamp(dot(c, axis), 0.0, len);
                    float d = length(c - axis * t);
                    float r = wide * (_NearFade.w + t / len);
                    camFade = (half)smoothstep(r, r + max(_NearFade.z, 1e-3), d);
                }
                o.camFade = camFade;
#endif
                return o;
            }

            half4 frag(Varyings i) : SV_Target
            {
                float3 V = normalize(GetWorldSpaceViewDir(i.positionWS));
                half facing = abs(dot(normalize(i.normalWS), V));
                half rim = pow(saturate(facing), 2.0h);
                half along = saturate(i.uv.y);
                half axial = smoothstep(0.0h, 0.06h, along) * pow(1.0h - along, 1.6h);
                float2 suv = i.screenPos.xy / i.screenPos.w;
                float scene = LinearEyeDepth(SampleSceneDepth(suv), _ZBufferParams);
                float fragDepth = LinearEyeDepth(i.positionCS.z, _ZBufferParams);
                half soft = saturate((scene - fragDepth) / max(_SoftDepth, 1e-3));
                half alpha = saturate(_Density * _Gain * _DiffuseCoefficient * rim * axial * soft);
                half3 color = _Color.rgb * alpha;
                color = MixFogColor(color, half3(0, 0, 0), i.fog);
#if defined(_FR_NEAR_FADE)
                // the shed look's near-camera fade (its own material only)
                UNITY_BRANCH
                if (_NearFade.y > 0.0)
                {
                    float viewDist = distance(i.positionWS, GetCameraPositionWS());
                    half nf = (half)smoothstep(_NearFade.x, _NearFade.y, viewDist) * i.camFade;
                    color *= nf;
                    alpha *= nf;
                }
#endif
                return half4(color, alpha);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
