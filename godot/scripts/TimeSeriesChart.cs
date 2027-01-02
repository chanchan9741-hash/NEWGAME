using System;
using System.Collections.Generic;
using Godot;

namespace MedievalKeep;

public sealed class ChartSeries
{
    public string Label { get; init; } = "";
    public Color LineColor { get; init; } = Colors.White;
    public List<float> Values { get; init; } = new();
    public bool FillArea { get; init; }
}

public partial class TimeSeriesChart : Control
{
    public string Title { get; set; } = "";
    public List<int> Days { get; } = new();
    public List<ChartSeries> Series { get; } = new();

    private Font? _font;

    public TimeSeriesChart()
    {
        CustomMinimumSize = new Vector2(380, 165);
        SizeFlagsHorizontal = SizeFlags.ExpandFill;
    }

    public override void _Draw()
    {
        _font ??= GetThemeDefaultFont();
        var rect = new Rect2(Vector2.Zero, Size);
        DrawRect(rect, new Color(0.082f, 0.092f, 0.108f, 0.96f));
        DrawRect(rect, new Color(1, 1, 1, 0.10f), false, 1.0f);

        if (_font != null && !string.IsNullOrEmpty(Title))
        {
            DrawString(_font, new Vector2(10, 18), Title, HorizontalAlignment.Left, -1, 12, new Color(0.88f, 0.78f, 0.54f));
        }

        // Legend top-right
        float lx = Size.X - 10.0f;
        for (int i = Series.Count - 1; i >= 0; i--)
        {
            ChartSeries s = Series[i];
            float tw = _font != null ? _font.GetStringSize(s.Label, HorizontalAlignment.Left, -1, 11).X : 40f;
            lx -= tw + 18f;
            DrawRect(new Rect2(lx, 10, 8, 8), s.LineColor);
            if (_font != null)
                DrawString(_font, new Vector2(lx + 11, 18), s.Label, HorizontalAlignment.Left, -1, 11, new Color(0.82f, 0.85f, 0.88f));
        }

        float padL = 44f, padR = 12f, padT = 28f, padB = 22f;
        float plotW = Math.Max(40f, Size.X - padL - padR);
        float plotH = Math.Max(40f, Size.Y - padT - padB);

        // Compute Y range across all series
        float minV = float.MaxValue, maxV = float.MinValue;
        int maxLen = 0;
        foreach (ChartSeries s in Series)
        {
            maxLen = Math.Max(maxLen, s.Values.Count);
            foreach (float v in s.Values)
            {
                if (v < minV) minV = v;
                if (v > maxV) maxV = v;
            }
        }
        if (maxLen == 0)
        {
            if (_font != null)
                DrawString(_font, new Vector2(padL + plotW * 0.30f, padT + plotH * 0.55f),
                           "데이터 수집 중 (2일차부터 표시)", HorizontalAlignment.Left, -1, 12, new Color(0.55f, 0.58f, 0.62f));
            return;
        }
        if (minV > 0f) minV = 0f;
        if (MathF.Abs(maxV - minV) < 10f) maxV = minV + 10f;

        // Horizontal gridlines & Y ticks
        for (int g = 0; g <= 3; g++)
        {
            float frac = g / 3.0f;
            float y = padT + plotH * (1.0f - frac);
            DrawLine(new Vector2(padL, y), new Vector2(padL + plotW, y), new Color(1, 1, 1, 0.08f), 1.0f);
            float val = minV + (maxV - minV) * frac;
            if (_font != null)
                DrawString(_font, new Vector2(4, y + 4), $"{val:0}", HorizontalAlignment.Left, padL - 6, 10, new Color(0.60f, 0.64f, 0.68f));
        }

        // Zero baseline if negative values exist
        if (minV < 0f && maxV > 0f)
        {
            float zFrac = (0f - minV) / (maxV - minV);
            float zy = padT + plotH * (1.0f - zFrac);
            DrawLine(new Vector2(padL, zy), new Vector2(padL + plotW, zy), new Color(0.84f, 0.72f, 0.48f, 0.35f), 1.2f);
        }

        // Plot each series
        foreach (ChartSeries s in Series)
        {
            int n = s.Values.Count;
            if (n == 0) continue;
            var pts = new Vector2[n];
            for (int i = 0; i < n; i++)
            {
                float x = n == 1 ? (padL + plotW * 0.5f) : (padL + (plotW * i) / (n - 1));
                float fy = (s.Values[i] - minV) / (maxV - minV);
                float y = padT + plotH * (1.0f - fy);
                pts[i] = new Vector2(x, y);
            }

            if (s.FillArea && n >= 2)
            {
                var poly = new Vector2[n + 2];
                for (int i = 0; i < n; i++) poly[i] = pts[i];
                poly[n] = new Vector2(pts[n - 1].X, padT + plotH);
                poly[n + 1] = new Vector2(pts[0].X, padT + plotH);
                DrawColoredPolygon(poly, new Color(s.LineColor.R, s.LineColor.G, s.LineColor.B, 0.14f));
            }
            if (n >= 2)
                DrawPolyline(pts, s.LineColor, 2.0f, antialiased: true);
            for (int i = 0; i < n; i++)
                DrawCircle(pts[i], n <= 12 ? 2.6f : 1.8f, s.LineColor);
        }

        // X-axis Day labels
        if (_font != null && Days.Count > 0)
        {
            DrawString(_font, new Vector2(padL, Size.Y - 6), $"D{Days[0]}", HorizontalAlignment.Left, -1, 10, new Color(0.58f, 0.62f, 0.66f));
            if (Days.Count > 1)
                DrawString(_font, new Vector2(padL + plotW - 28, Size.Y - 6), $"D{Days[^1]}", HorizontalAlignment.Left, -1, 10, new Color(0.58f, 0.62f, 0.66f));
        }
    }
}
