.pragma library

function mix(base, tint, amount) {
    return Qt.rgba(base.r + (tint.r - base.r) * amount,
                   base.g + (tint.g - base.g) * amount,
                   base.b + (tint.b - base.b) * amount, 1);
}

function isDark(color) {
    return .2126 * color.r + .7152 * color.g + .0722 * color.b < .5;
}

function contrastInk(color) {
    function linear(value) { return value <= .04045 ? value / 12.92 : Math.pow((value + .055) / 1.055, 2.4); }
    const luminance = .2126 * linear(color.r) + .7152 * linear(color.g) + .0722 * linear(color.b);
    return luminance > .179 ? "#000000" : "#ffffff";
}

function colors(darkFallback, theme) {
    const tone = theme || {};
    const window = Qt.color(tone.top || (darkFallback ? "#14171b" : "#fafbfc"));
    const dark = isDark(window);
    const bottom = Qt.color(tone.bottom || window);
    const text = Qt.color(tone.text || (dark ? "#f0f4f7" : "#202a34"));
    const accent = Qt.color(tone.accent || (dark ? "#a0dfd3" : "#17655c"));
    const control = mix(window, text, .085);
    const white = Qt.rgba(1, 1, 1, 1);
    const black = Qt.rgba(0, 0, 0, 1);
    return {
        dark: dark, window: window, bottom: bottom, text: text, accent: accent,
        header: mix(mix(window, bottom, .45), text, .035),
        surface: mix(mix(window, bottom, .28), text, .05),
        preview: mix(bottom, text, .08),
        control: control, hover: mix(window, text, .12), selected: mix(window, accent, .20),
        edge: mix(window, text, .45), rule: mix(window, text, .16),
        muted: mix(text, window, .27), disabled: mix(text, window, .50),
        primary: accent, primaryHover: mix(accent, white, .10), primaryDown: mix(accent, black, .12),
        primaryText: contrastInk(accent),
        danger: dark ? "#f2b6ad" : "#96372e", dangerHover: dark ? "#f8cac3" : "#a53e34",
        dangerDown: dark ? "#eba399" : "#7b2a23", dangerText: dark ? "#44231e" : "#ffffff",
        focus: accent, switchOff: control, switchOn: accent, switchThumb: contrastInk(accent)
    };
}

function forControl(control) {
    const palette = control.palette;
    return colors(isDark(palette.window), {
        top: palette.window, bottom: palette.alternateBase,
        text: palette.windowText, accent: palette.highlight
    });
}
