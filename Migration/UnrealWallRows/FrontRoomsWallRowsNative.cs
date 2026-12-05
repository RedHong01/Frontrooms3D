using System;
using System.Runtime.InteropServices;

internal static partial class FrontRoomsWallRowsNative
{
    static readonly float[] RayCos = new float[WrRays];
    static readonly float[] RaySin = new float[WrRays];

    static FrontRoomsWallRowsNative()
    {
        for (int index = 0; index < WrRays; ++index)
        {
            double angle = index * (2.0 * Math.PI / WrRays);
            RayCos[index] = (float)Math.Cos(angle);
            RaySin[index] = (float)Math.Sin(angle);
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsWallRowsAbiVersion")]
    internal static uint AbiVersion() => 1;

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsWallRowsBake")]
    internal static unsafe int Bake(WrCellRec* cells, int cellCount, WrRowIn* rows, int rowCount,
        ushort* outputBits, int outputCount, float rootY) =>
        BakeRows(cells, cellCount, rows, rowCount, outputBits, outputCount, rootY, null);

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsWallRowsBakeWithRaw")]
    internal static unsafe int BakeWithRaw(WrCellRec* cells, int cellCount, WrRowIn* rows, int rowCount,
        ushort* outputBits, int outputCount, float rootY, float* rawBins, int rawCount)
    {
        if (rawBins == null || rawCount != outputCount) return -1;
        return BakeRows(cells, cellCount, rows, rowCount, outputBits, outputCount, rootY, rawBins);
    }

    static unsafe int BakeRows(WrCellRec* cells, int cellCount, WrRowIn* rows, int rowCount,
        ushort* outputBits, int outputCount, float rootY, float* rawBins)
    {
        if (cells == null || cellCount != WrT * WrT || rows == null || rowCount < 1 || rowCount > WrJobRows ||
            outputBits == null || outputCount != rowCount * WrK * 4 || !float.IsFinite(rootY))
            return -1;

        for (int index = 0; index < rowCount; ++index)
        {
            ref readonly var row = ref rows[index];
            if (row.w < 1 || row.w > WrMaxW || !float.IsFinite(row.x0) || !float.IsFinite(row.z0) ||
                !float.IsFinite(row.ly) || !float.IsFinite(row.cap) || row.cap <= 0f ||
                row.x0 <= 0f || row.z0 <= 0f || row.x0 >= row.w * WrCellSize || row.z0 >= row.w * WrCellSize)
                return -2;
        }

        var solver = new WallRowJob
        {
            cells = new Span<WrCellRec>(cells, cellCount),
            rayCos = RayCos, raySin = RaySin,
            rows = new Span<WrRowIn>(rows, rowCount),
            bakeK = new byte[rowCount * 2 * WrEdgeCap],
            bakeF = new float[rowCount * 10 * WrEdgeCap],
            bakeP = new byte[rowCount * WrPostCap],
            outBins = rawBins != null ? new Span<float>(rawBins, outputCount) : new float[outputCount],
            outHalves = new Span<ushort>(outputBits, outputCount),
            rcx = 0, rcy = 0, rootY = rootY
        };
        for (int index = 0; index < rowCount; ++index) solver.Execute(index);
        return 0;
    }
}
