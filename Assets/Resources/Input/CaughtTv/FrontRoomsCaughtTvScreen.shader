// The caught TV's full-screen quad (interaction line, 2026-12-20; Scripts/Input/CaughtTv/FrontRoomsCaughtTvPicture.cs draws it on an overlay
// canvas, opaque over everything). _Mix 0: the copy of the game's last frame, pixel for pixel and in its colours. Up to 1 it turns into the
// stage's picture (linear, its luma), mixed by eye (square root of linear light) as in the approved films, so the colours ease out with it.
// One step of dither where the stage shows, in the display's own sRGB steps: its dark room would band. Everything is read by the quad's own
// uv, so a canvas turned over to a camera draws the same. In Resources so Shader.Find has it in a build; WebGL keeps today's card. ASCII only.
Shader "Hidden/FrontRooms/CaughtTvScreen"
{
    Properties
    {
        [HideInInspector] _MainTex ("Not used (uGUI asks for it)", 2D) = "white" {}
        _Copy ("The game's last frame (sRGB)", 2D) = "black" {}
        _Stage ("The stage's picture (linear; its luma is shown)", 2D) = "black" {}
        _Mix ("From the copy to the stage", Range(0, 1)) = 0
        _Colour ("The stage's own colours (the way back)", Range(0, 1)) = 0
        _Tick ("Thirtieths of a second, for the dither", Float) = 0
    }
    SubShader
    {
        Tags { "Queue" = "Transparent" "IgnoreProjector" = "True" "RenderType" = "Opaque" "PreviewType" = "Plane" }
        Cull Off
        ZWrite Off
        ZTest [unity_GUIZTestMode]
        Blend Off
        Pass
        {
            Name "Default"
            CGPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #pragma target 3.5
            #pragma exclude_renderers gles gles3 glcore webgpu
            // In the Editor a shader still compiling draws a placeholder: here that is a flash over the whole screen.
            #pragma editor_sync_compilation
            #include "UnityCG.cginc"

            sampler2D _Copy, _Stage;
            float _Mix, _Colour, _Tick;

            struct A { float4 vertex : POSITION; float2 uv : TEXCOORD0; };
            struct V { float4 cs : SV_POSITION; float2 uv : TEXCOORD0; };

            V Vert(A i)
            {
                V o;
                o.cs = UnityObjectToClipPos(i.vertex);
                o.uv = i.uv;
                return o;
            }

            float Hash(uint x, uint y, uint f)
            {
                uint h = (x * 1597334673u) ^ (y * 3812015801u) ^ (f * 2798796415u);
                h ^= h >> 16; h *= 0x7feb352du;
                h ^= h >> 15; h *= 0x846ca68bu;
                h ^= h >> 16;
                return (float)h * (1.0 / 4294967296.0);
            }

            float4 Frag(V i) : SV_Target
            {
                float4 uv = float4(i.uv, 0.0, 0.0);
                float3 copy = tex2Dlod(_Copy, uv).rgb;
                if (_Mix <= 0.0) return float4(copy, 1.0);
                float3 stage = tex2Dlod(_Stage, uv).rgb;
                float3 grey = dot(stage, float3(0.2126, 0.7152, 0.0722));
                float3 o = lerp(sqrt(copy), sqrt(saturate(lerp(grey, stage, _Colour))), _Mix);
                o *= o;
                float3 shown = float3(LinearToGammaSpaceExact(o.r), LinearToGammaSpaceExact(o.g), LinearToGammaSpaceExact(o.b));
                uint2 px = (uint2)i.cs.xy;
                shown = saturate(shown + (Hash(px.x, px.y, (uint)_Tick) - 0.5) * (1.0 / 255.0) * _Mix);
                return float4(GammaToLinearSpaceExact(shown.r), GammaToLinearSpaceExact(shown.g), GammaToLinearSpaceExact(shown.b), 1.0);
            }
            ENDCG
        }
    }
}
