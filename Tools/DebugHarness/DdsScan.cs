using System;
using System.IO;

public static class DdsScan
{
    static float Half(ushort h)
    {
        int s = (h >> 15) & 1, e = (h >> 10) & 0x1F, m = h & 0x3FF;
        if (e == 31) return m != 0 ? float.NaN : (s != 0 ? float.NegativeInfinity : float.PositiveInfinity);
        float v = e == 0 ? m * (1f / 16777216f) : (float)((1024 + m) * Math.Pow(2, e - 25));
        return s != 0 ? -v : v;
    }

    // Scans a 16 bit float DDS (2D, e.g. saved with pixtool save-resource) and reports NaN/Inf/max statistics.
    // Usage (PowerShell): Add-Type -Path DdsScan.cs; [DdsScan]::Scan("rt.dds", <channel count>)
    public static string Scan(string path) { return Scan(path, 4); }
    public static string Scan(string path, int channels)
    {
        byte[] d = File.ReadAllBytes(path);
        int height = BitConverter.ToInt32(d, 12), width = BitConverter.ToInt32(d, 16);
        int offset = 128;
        if (BitConverter.ToUInt32(d, 84) == 0x30315844) offset += 20; // 'DX10'
        long nan = 0, inf = 0, neg = 0; float max = 0; int minX = int.MaxValue, minY = int.MaxValue, maxX = -1, maxY = -1;
        int fx = -1, fy = -1; long[] nanPerChannel = new long[4];
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                int i = offset + (y * width + x) * channels * 2;
                bool bad = false;
                for (int c = 0; c < channels; c++)
                {
                    float v = Half(BitConverter.ToUInt16(d, i + c * 2));
                    if (float.IsNaN(v)) { nan++; bad = true; nanPerChannel[c]++; }
                    else if (float.IsInfinity(v)) { inf++; bad = true; }
                    else { if (v > max) max = v; if (v < 0) neg++; }
                }
                if (bad) { if (fx < 0) { fx = x; fy = y; } minX = Math.Min(minX, x); minY = Math.Min(minY, y); maxX = Math.Max(maxX, x); maxY = Math.Max(maxY, y); }
            }
        return string.Format("{0}x{1} NaN={2} Inf={3} negative={4} max={5} badRect=({6},{7})-({8},{9}) first=({10},{11})",
            width, height, nan, inf, neg, max, minX, minY, maxX, maxY, fx, fy) + string.Format(" NaN per channel R={0} G={1} B={2} A={3}", nanPerChannel[0], nanPerChannel[1], nanPerChannel[2], nanPerChannel[3]);
    }
}


