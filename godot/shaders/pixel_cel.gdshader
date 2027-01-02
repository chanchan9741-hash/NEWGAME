shader_type spatial;
render_mode unshaded, cull_disabled;

uniform vec4 base_color = vec4(1.0, 1.0, 1.0, 1.0);
uniform vec3 mat_tint = vec3(1.0, 1.0, 1.0);
uniform float is_emissive = 0.0;
uniform float spec_boost = 0.0;

varying vec3 world_normal;

void vertex() {
    world_normal = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
    vec3 base_col = clamp(base_color.rgb * mat_tint, 0.0, 1.0);

    if (is_emissive > 0.5) {
        ALBEDO = base_col;
        ALPHA = 1.0;
    } else {
        vec3 N = normalize(world_normal);
        vec3 L = normalize(vec3(0.32, 0.80, 0.50));
        vec3 F = normalize(vec3(0.76, 0.40, -0.50));
        vec3 R = normalize(vec3(-0.58, 0.58, -0.55));
        vec3 V = normalize(vec3(0.6123724, 0.5, 0.6123724));

        float ndl = max(dot(N, L), 0.0);
        float ndf = max(dot(N, F), 0.0);
        float ndr = max(dot(N, R), 0.0);

        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), 18.0) * spec_boost;

        float hemi = 0.5 + 0.5 * N.y;
        float shade = 0.30 + 0.16 * hemi + 0.86 * ndl + 0.20 * ndf + 0.14 * ndr + 0.42 * spec;

        vec3 mult;
        vec3 add_c;
        if (shade < 0.46) {
            mult = vec3(0.64, 0.62, 0.72);
            add_c = vec3(0.00, 0.00, 0.02);
        } else if (shade < 0.74) {
            mult = vec3(0.84, 0.83, 0.88);
            add_c = vec3(0.00, 0.00, 0.01);
        } else if (shade < 1.04) {
            mult = vec3(1.02, 1.01, 0.98);
            add_c = vec3(0.01, 0.01, 0.00);
        } else if (shade < 1.26 || spec_boost < 0.5) {
            mult = vec3(1.18, 1.15, 1.06);
            add_c = vec3(0.03, 0.02, 0.00);
        } else {
            mult = vec3(1.38, 1.35, 1.24);
            add_c = vec3(0.08, 0.07, 0.04);
        }

        ALBEDO = clamp(base_col * mult + add_c, 0.0, 1.0);
        ALPHA = 1.0;
    }
}
