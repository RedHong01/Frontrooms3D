// The world dim behind the raised phone (FrontRoomsPhoneBody; player_phone.md section 3): one full-screen triangle that
// multiplies the frame by _FR_PhoneDim (0.80 at full raise, ramped on the raise curve, constant while raised). Drawn in the
// phone's pass before the phone, so the phone itself and the HUD (drawn later) are not dimmed. The game-visual line's.
Shader "Hidden/FrontRooms/PhoneDim"
{
    SubShader
    {
        Tags { "RenderPipeline" = "UniversalPipeline" }
        Pass
        {
            Name "PhoneDim"
            ZTest Always
            ZWrite Off
            Cull Off
            Blend DstColor Zero

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            float _FR_PhoneDim;

            struct Varyings { float4 positionCS : SV_POSITION; };

            Varyings Vert(uint vertexID : SV_VertexID)
            {
                Varyings o;
                o.positionCS = GetFullScreenTriangleVertexPosition(vertexID);
                return o;
            }

            half4 Frag(Varyings input) : SV_Target
            {
                half k = (half)saturate(_FR_PhoneDim);
                return half4(k, k, k, 1.0h);
            }
            ENDHLSL
        }
    }
    Fallback Off
}
