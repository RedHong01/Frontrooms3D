// Black, for the caught TV's set (interaction line, 2026-12-20; Scripts/Input/CaughtTv/FrontRoomsCaughtTvStage.cs): the recess between
// the bezel and the glass; and, with _ZTest at Never, the kit's own screen slot, which draws nothing while our glass stands in for it.
// The recess is in the depth and normals passes too: the ambient occlusion on the bezel reads them. (URP's Unlit would do, but no
// material in Resources keeps its opaque variant in a build.) ASCII only, no keywords. In Resources so Shader.Find has it in a build.
Shader "Hidden/FrontRooms/CaughtTvDark"
{
    Properties { _ZTest ("4 draws, 1 hides (CompareFunction)", Float) = 4 }
    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" "Queue" = "Geometry" }
        Cull Off
        ZWrite On
        ZTest [_ZTest]

        HLSLINCLUDE
        #pragma target 3.5
        #pragma exclude_renderers gles gles3 glcore webgpu
        #pragma editor_sync_compilation
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
        struct Attributes { float4 positionOS : POSITION; float3 normalOS : NORMAL; };
        struct Varyings { float4 positionCS : SV_POSITION; float3 normalWS : TEXCOORD0; };
        Varyings Vert(Attributes i)
        {
            Varyings o;
            o.positionCS = TransformObjectToHClip(i.positionOS.xyz);
            o.normalWS = TransformObjectToWorldNormal(i.normalOS);
            return o;
        }
        ENDHLSL

        Pass
        {
            Name "CaughtTvDark"
            Tags { "LightMode" = "UniversalForward" }
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            half4 Frag(Varyings i) : SV_Target { return half4(0.0001h, 0.0001h, 0.0001h, 1.0h); }
            ENDHLSL
        }
        Pass
        {
            Name "DepthOnly"
            Tags { "LightMode" = "DepthOnly" }
            ColorMask R
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            half Frag(Varyings i) : SV_Target { return i.positionCS.z; }
            ENDHLSL
        }
        Pass
        {
            Name "DepthNormalsOnly"
            Tags { "LightMode" = "DepthNormalsOnly" }
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            half4 Frag(Varyings i) : SV_Target { return half4(normalize(i.normalWS), 0.0); }
            ENDHLSL
        }
    }
}
