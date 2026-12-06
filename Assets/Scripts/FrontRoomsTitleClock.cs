using UnityEngine;

/// <summary>
/// The title budget's diagnostic frame clock (FrontRooms3DGame.TitleBudget.OwnMs). Its Update runs before every other script's
/// (execution order -32000) and stamps the start of the frame's scripts; TitleBudget stamps the end at the game camera's
/// endContextRendering. That span holds the render-thread, GPU and vsync waits, so the budget follows the frame time instead (AIMD,
/// 技术美术's hr2 runs, 12-05 16:3x) and this clock only feeds OwnMs for the logs. Made by TitleBudget on first use, hidden, kept
/// across scenes. It does nothing else: no sound, no input, no drawing.
/// </summary>
[DefaultExecutionOrder(-32000)]
public sealed class FrontRoomsTitleClock : MonoBehaviour
{
    void Update() => FrontRooms3DGame.TitleBudget.FrameStart();
}
