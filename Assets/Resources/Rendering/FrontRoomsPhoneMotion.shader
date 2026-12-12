// STP's view of the raised phone (FrontRoomsPhoneBody's "FR Phone motion" pass; the game-visual line's). Drawn as the override of
// the phone's renderers (layer 29) right after the phone pass, with the phone's own view and jittered lens-shifted projection, into
// the camera's depth attachment: pass 0 first sends the phone's pixels to the far plane (as the phone pass's punch did), then
// pass 1 or 2 draws them again with ZTest LEqual and ZWrite On, so each pixel ends with the phone's nearest surface, whatever
// stands in the world. Target 0, the camera's motion-vector target (RG16F): that point's motion from the last frame to this one,
// unjittered, in URP's convention (MotionVectorsCommon.hlsl CalcNdcMotionVectorFromCsPositions: half the NDC difference, y turned
// where the UV starts at the top), from the phone's unjittered view-projection this frame (_FR_PhoneMotionCurVP) and last frame
// (_FR_PhoneMotionPrevVP, with the renderer's last object-to-world, _FR_PhoneMotionPrevM). Pass 2 also writes target 1, the depth
// copy STP reads (_CameraDepthTexture as R32F, raw device depth as URP's copy writes it): the phone's own depth, near.
Shader "Hidden/FrontRooms/PhoneMotion"
{
    SubShader
    {
        Tags { "RenderPipeline" = "UniversalPipeline" "RenderType" = "Opaque" }

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

        float4x4 _FR_PhoneMotionCurVP;
        float4x4 _FR_PhoneMotionPrevVP;
        float4x4 _FR_PhoneMotionPrevM;

        struct Attributes
        {
            float4 positionOS : POSITION;
        };

        struct Varyings
        {
            float4 positionCS : SV_POSITION;
            float4 currentCS : TEXCOORD0;
            float4 previousCS : TEXCOORD1;
        };

        Varyings Vert(Attributes input)
        {
            Varyings o;
            float3 positionWS = TransformObjectToWorld(input.positionOS.xyz);
            // jittered, as the phone was just drawn (the pass sets the phone's view and projection)
            o.positionCS = TransformWorldToHClip(positionWS);
            o.currentCS = mul(_FR_PhoneMotionCurVP, float4(positionWS, 1.0));
            o.previousCS = mul(_FR_PhoneMotionPrevVP, mul(_FR_PhoneMotionPrevM, float4(input.positionOS.xyz, 1.0)));
            return o;
        }

        float2 Motion(Varyings input)
        {
            float2 current = input.currentCS.xy / input.currentCS.w;
            float2 previous = input.previousCS.xy / input.previousCS.w;
            float2 velocity = current - previous;
            #if UNITY_UV_STARTS_AT_TOP
                velocity.y = -velocity.y;
            #endif
            return velocity * 0.5;
        }
        ENDHLSL

        Pass
        {
            Name "PhoneMotionPunch"
            ZTest Always
            ZWrite On
            ColorMask 0
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag

            float Frag(Varyings input) : SV_Depth
            {
                return UNITY_RAW_FAR_CLIP_VALUE;
            }
            ENDHLSL
        }

        Pass
        {
            Name "PhoneMotion"
            ZTest LEqual
            ZWrite On
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag

            float4 Frag(Varyings input) : SV_Target
            {
                return float4(Motion(input), 0.0, 0.0);
            }
            ENDHLSL
        }

        Pass
        {
            Name "PhoneMotionDepth"
            ZTest LEqual
            ZWrite On
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag

            struct Targets
            {
                float4 motion : SV_Target0;
                float depth : SV_Target1;
            };

            Targets Frag(Varyings input)
            {
                Targets o;
                o.motion = float4(Motion(input), 0.0, 0.0);
                o.depth = input.positionCS.z;
                return o;
            }
            ENDHLSL
        }
    }
    Fallback Off
}
