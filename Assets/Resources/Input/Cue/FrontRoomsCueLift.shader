// The interact cue's lift (交互设计, 2026-12-09; Scripts/Input/Cue/FrontRoomsInteractCue.cs draws it). Over the aimed object's own
// visible pixels after transparents (depth-tested, no depth write): pass 0 multiplies the picture (Blend DstColor One gives
// dst x (1 + k)); pass 1 adds a little paper self-light, so an unlit key still answers. _CueGain is the fade (0..1; half on a
// large target). In Resources so Shader.Find has it in a build.
Shader "Hidden/FrontRooms/CueLift"
{
    Properties
    {
        _CueAmount ("Amount", Float) = 0.3
        _CueColor ("Colour", Color) = (0.957, 0.945, 0.91, 1)
        _CueLift ("Lift", Float) = 0.04
        _CueGain ("Gain", Float) = 1
    }
    SubShader
    {
        Tags { "RenderPipeline" = "UniversalPipeline" "Queue" = "Transparent" }
        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
        CBUFFER_START(UnityPerMaterial)
            half4 _CueColor;
            half _CueAmount;
            half _CueLift;
            half _CueGain;
        CBUFFER_END
        struct Attributes { float4 positionOS : POSITION; };
        struct Varyings { float4 positionCS : SV_POSITION; };
        Varyings Vert(Attributes i) { Varyings o; o.positionCS = TransformObjectToHClip(i.positionOS.xyz); return o; }
        ENDHLSL
        Pass
        {
            Name "CueMultiply"
            Blend DstColor One
            ZWrite Off
            ZTest LEqual
            Offset -1, -1
            Cull Back
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            half4 Frag(Varyings i) : SV_Target { half k = _CueAmount * _CueGain; return half4(k, k, k, 0.0h); }
            ENDHLSL
        }
        Pass
        {
            Name "CueLift"
            Blend One One
            ZWrite Off
            ZTest LEqual
            Offset -1, -1
            Cull Back
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            half4 Frag(Varyings i) : SV_Target { return half4(_CueColor.rgb * (_CueLift * _CueGain), 0.0h); }
            ENDHLSL
        }
    }
}
