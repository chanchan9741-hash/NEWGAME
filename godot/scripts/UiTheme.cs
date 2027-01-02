using Godot;

namespace MedievalKeep;

/// <summary>
/// Faithful Matte Charcoal &amp; Warm Sand design system matching Medieval Keep v1.2.
/// Clean hairlines, warm gold bottom accent bars on active tabs/controls, color-coded sliders, zero box-soup.
/// </summary>
public static class UiTheme
{
    public static readonly Color ColBg         = new(0.078f, 0.102f, 0.086f, 1.00f);
    public static readonly Color ColPanel      = new(0.063f, 0.071f, 0.082f, 0.96f);
    public static readonly Color ColPanelHdr   = new(0.090f, 0.098f, 0.114f, 0.98f);
    public static readonly Color ColCard       = new(0.098f, 0.110f, 0.129f, 0.96f);
    public static readonly Color ColCardHover  = new(0.141f, 0.157f, 0.184f, 1.00f);
    public static readonly Color ColCardActive = new(0.165f, 0.161f, 0.141f, 1.00f);
    public static readonly Color ColBorder     = new(1.000f, 1.000f, 1.000f, 0.11f);
    public static readonly Color ColDivider    = new(1.000f, 1.000f, 1.000f, 0.07f);
    public static readonly Color ColText       = new(0.925f, 0.918f, 0.894f, 1.00f);
    public static readonly Color ColMuted      = new(0.612f, 0.635f, 0.667f, 1.00f);
    public static readonly Color ColGold       = new(0.839f, 0.722f, 0.478f, 1.00f);
    public static readonly Color ColGood       = new(0.494f, 0.722f, 0.557f, 1.00f);
    public static readonly Color ColBad        = new(0.800f, 0.361f, 0.376f, 1.00f);
    public static readonly Color ColWarn       = new(0.831f, 0.573f, 0.337f, 1.00f);
    public static readonly Color ColBlue       = new(0.463f, 0.659f, 0.808f, 1.00f);
    public static readonly Color ColPlum       = new(0.651f, 0.494f, 0.761f, 1.00f);

    public static StyleBoxFlat MakePanelBox(Color bg, Color border, int radius = 6, int padX = 14, int padY = 10, bool goldTopAccent = false)
    {
        var sb = new StyleBoxFlat
        {
            BgColor = bg,
            BorderColor = border,
            BorderWidthLeft = 1,
            BorderWidthRight = 1,
            BorderWidthBottom = 1,
            BorderWidthTop = 1,
            CornerRadiusTopLeft = radius,
            CornerRadiusTopRight = radius,
            CornerRadiusBottomLeft = radius,
            CornerRadiusBottomRight = radius,
            ContentMarginLeft = padX,
            ContentMarginRight = padX,
            ContentMarginTop = goldTopAccent ? padY + 2 : padY,
            ContentMarginBottom = padY
        };
        return sb;
    }

    public static void AttachGoldTopBar(Control modalParent)
    {
        var bar = new ColorRect
        {
            Name = "GoldTopBar",
            Color = ColGold,
            MouseFilter = Control.MouseFilterEnum.Ignore
        };
        bar.SetAnchorsPreset(Control.LayoutPreset.TopWide);
        bar.OffsetLeft = 2; bar.OffsetRight = -2;
        bar.OffsetTop = 0; bar.OffsetBottom = 2;
        modalParent.AddChild(bar);
    }

    public static StyleBoxFlat MakeFlatButton(Color bg, Color border, bool goldBottomBar = false, bool goldLeftBar = false, int radius = 5, int padX = 10, int padY = 6)
    {
        var sb = new StyleBoxFlat
        {
            BgColor = bg,
            BorderColor = goldBottomBar || goldLeftBar ? ColGold : border,
            BorderWidthLeft = goldLeftBar ? 3 : (goldBottomBar ? 0 : 1),
            BorderWidthRight = goldBottomBar || goldLeftBar ? 0 : 1,
            BorderWidthTop = goldBottomBar || goldLeftBar ? 0 : 1,
            BorderWidthBottom = goldBottomBar ? 2 : (goldLeftBar ? 0 : 1),
            CornerRadiusTopLeft = radius,
            CornerRadiusTopRight = radius,
            CornerRadiusBottomLeft = goldBottomBar ? 2 : radius,
            CornerRadiusBottomRight = goldBottomBar ? 2 : radius,
            ContentMarginLeft = padX,
            ContentMarginRight = padX,
            ContentMarginTop = padY,
            ContentMarginBottom = padY
        };
        return sb;
    }

    public static StyleBoxFlat MakeSliderFill(Color color) => new()
    {
        BgColor = color,
        CornerRadiusTopLeft = 3, CornerRadiusTopRight = 3,
        CornerRadiusBottomLeft = 3, CornerRadiusBottomRight = 3,
        ContentMarginTop = 3, ContentMarginBottom = 3
    };

    public static void StyleSlider(HSlider sl, Color fillColor)
    {
        sl.AddThemeStyleboxOverride("slider", new StyleBoxFlat
        {
            BgColor = new Color(0.14f, 0.16f, 0.19f, 1.0f),
            CornerRadiusTopLeft = 3, CornerRadiusTopRight = 3,
            CornerRadiusBottomLeft = 3, CornerRadiusBottomRight = 3,
            ContentMarginTop = 3, ContentMarginBottom = 3
        });
        sl.AddThemeStyleboxOverride("grabber_area", MakeSliderFill(fillColor));
        sl.AddThemeStyleboxOverride("grabber_area_highlight", MakeSliderFill(fillColor.Lightened(0.12f)));
    }

    public static void StyleGoldTabButton(Button b)
    {
        b.AddThemeStyleboxOverride("normal", MakeFlatButton(new Color(0.085f, 0.095f, 0.112f, 0.90f), ColBorder, false, false, 4, 10, 6));
        b.AddThemeStyleboxOverride("hover", MakeFlatButton(ColCardHover, new Color(1, 1, 1, 0.18f), false, false, 4, 10, 6));
        b.AddThemeStyleboxOverride("pressed", MakeFlatButton(ColCardActive, ColGold, goldBottomBar: true, false, 4, 10, 6));
        b.AddThemeColorOverride("font_pressed_color", ColGold);
    }

    public static void StyleDangerButton(Button b)
    {
        b.AddThemeStyleboxOverride("normal", MakeFlatButton(new Color(0.22f, 0.10f, 0.11f, 0.92f), new Color(0.80f, 0.36f, 0.38f, 0.40f), false, false, 4, 10, 5));
        b.AddThemeStyleboxOverride("hover", MakeFlatButton(new Color(0.32f, 0.13f, 0.14f, 1.0f), new Color(0.92f, 0.42f, 0.44f, 0.75f), false, false, 4, 10, 5));
        b.AddThemeColorOverride("font_color", new Color(0.96f, 0.72f, 0.72f));
    }

    public static Theme CreateMasterTheme()
    {
        var theme = new Theme();
        var font = new SystemFont
        {
            FontNames = new[] { "Malgun Gothic", "맑은 고딕", "Segoe UI", "Arial" },
            Antialiasing = TextServer.FontAntialiasing.Gray,
            SubpixelPositioning = TextServer.SubpixelPositioning.Auto
        };
        theme.DefaultFont = font;
        theme.DefaultFontSize = 13;

        theme.SetStylebox("panel", "PanelContainer", MakePanelBox(ColPanel, ColBorder, radius: 6, padX: 12, padY: 8));
        theme.SetStylebox("normal", "Button", MakeFlatButton(ColCard, ColBorder));
        theme.SetStylebox("hover", "Button", MakeFlatButton(ColCardHover, new Color(0.84f, 0.72f, 0.48f, 0.42f)));
        theme.SetStylebox("pressed", "Button", MakeFlatButton(ColCardActive, ColGold, goldBottomBar: true));
        theme.SetStylebox("disabled", "Button", MakeFlatButton(new Color(0.075f, 0.082f, 0.094f, 0.72f), new Color(1, 1, 1, 0.05f)));
        theme.SetColor("font_color", "Button", ColText);
        theme.SetColor("font_hover_color", "Button", new Color(1.0f, 0.98f, 0.92f));
        theme.SetColor("font_pressed_color", "Button", ColGold);
        theme.SetColor("font_disabled_color", "Button", new Color(0.42f, 0.45f, 0.49f));
        theme.SetColor("font_color", "Label", ColText);

        theme.SetStylebox("separator", "HSeparator", new StyleBoxFlat { BgColor = ColDivider, ContentMarginTop = 1, ContentMarginBottom = 0 });
        theme.SetStylebox("background", "ProgressBar", new StyleBoxFlat { BgColor = new Color(0.12f, 0.14f, 0.16f), CornerRadiusTopLeft = 3, CornerRadiusTopRight = 3, CornerRadiusBottomLeft = 3, CornerRadiusBottomRight = 3 });
        theme.SetStylebox("fill", "ProgressBar", new StyleBoxFlat { BgColor = ColGood, CornerRadiusTopLeft = 3, CornerRadiusTopRight = 3, CornerRadiusBottomLeft = 3, CornerRadiusBottomRight = 3 });

        theme.SetStylebox("slider", "HSlider", new StyleBoxFlat { BgColor = new Color(0.14f, 0.16f, 0.19f), CornerRadiusTopLeft = 3, CornerRadiusTopRight = 3, CornerRadiusBottomLeft = 3, CornerRadiusBottomRight = 3, ContentMarginTop = 3, ContentMarginBottom = 3 });
        theme.SetStylebox("grabber_area", "HSlider", MakeSliderFill(ColGold));
        theme.SetStylebox("grabber_area_highlight", "HSlider", MakeSliderFill(ColGold.Lightened(0.12f)));

        return theme;
    }

    public static TextureRect MakeIcon(Texture2D? tex, int size = 18) => new()
    {
        Texture = tex,
        CustomMinimumSize = new Vector2(size, size),
        ExpandMode = TextureRect.ExpandModeEnum.IgnoreSize,
        StretchMode = TextureRect.StretchModeEnum.KeepAspectCentered,
        MouseFilter = Control.MouseFilterEnum.Ignore
    };
}
