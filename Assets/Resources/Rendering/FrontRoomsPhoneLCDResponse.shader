// The phone screen's response (FrontRoomsPhoneLcd; R1: an STN panel takes about 200 ms): one step of the shown picture
// toward the content per frame, Graphics.Blit(content, next, this) with _FR_LCDPrev the picture shown so far.
// _FR_LCDRate.x is the share of the way a dot that darkens moves this frame, .y a dot that clears. R = ink, one texel per
// dot, so it samples by point. The game-visual line's.
Shader "Hidden/FrontRooms/PhoneLCDResponse"
{
    Properties
    {
        _MainTex ("Content", 2D) = "black" {}
        _FR_LCDPrev ("Shown so far", 2D) = "black" {}
    }
    SubShader
    {
        Tags { "RenderPipeline" = "UniversalPipeline" }
        Pass
        {
            Name "PhoneLCDResponse"
            ZTest Always
            ZWrite Off
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            TEXTURE2D(_MainTex);
            TEXTURE2D(_FR_LCDPrev);
            float4 _FR_LCDRate;

            struct Attributes { float4 positionOS : POSITION; float2 uv : TEXCOORD0; };
            struct Varyings { float4 positionCS : SV_POSITION; float2 uv : TEXCOORD0; };

            Varyings Vert(Attributes input)
            {
                Varyings o;
                o.positionCS = TransformObjectToHClip(input.positionOS.xyz);
                o.uv = input.uv;
                return o;
            }

            half4 Frag(Varyings input) : SV_Target
            {
                half target = SAMPLE_TEXTURE2D_LOD(_MainTex, sampler_PointClamp, input.uv, 0).r;
                half prev = SAMPLE_TEXTURE2D_LOD(_FR_LCDPrev, sampler_PointClamp, input.uv, 0).r;
                half a = target > prev ? (half)_FR_LCDRate.x : (half)_FR_LCDRate.y;
                half v = lerp(prev, target, a);
                return half4(v, v, v, 1.0h);
            }
            ENDHLSL
        }
    }
    Fallback Off
}
