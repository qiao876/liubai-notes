#version 440
layout(location=0) in vec2 qt_TexCoord0;
layout(location=0) out vec4 fragColor;
layout(std140,binding=0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;
    vec2 offset;
    vec2 extent;
    vec2 pointer;
    vec2 velocity;
    float radius;
    float pressed;
    float strength;
    float phase;
    float pigment;
    float shadeBase;
    float lightTheme;
    float readingHeight;
};
layout(binding=1) uniform sampler2D source;

float distanceToGlass(vec2 p) {
    vec2 q = abs(p - size * .5) - (size * .5 - vec2(radius));
    return length(max(q, 0.)) + min(max(q.x, q.y), 0.) - radius;
}

vec3 spectrum(float x) {
    vec3 cyan = vec3(.01, 1., .94);
    vec3 cobalt = vec3(.08, .29, 1.);
    vec3 purple = vec3(.59, .09, 1.);
    vec3 pink = vec3(1., .08, .57);
    vec3 gold = vec3(1., .72, .12);
    vec3 lime = vec3(.63, 1., .18);
    float k = fract(x) * 6.;
    vec3 a = mix(cyan, cobalt, smoothstep(0., 1., k));
    a = mix(a, purple, smoothstep(1., 2., k));
    a = mix(a, pink, smoothstep(2., 3., k));
    a = mix(a, gold, smoothstep(3., 4., k));
    a = mix(a, lime, smoothstep(4., 5., k));
    return mix(a, cyan, smoothstep(5., 6., k));
}

void main() {
    vec2 p = qt_TexCoord0 * size;
    float d = distanceToGlass(p);
    float mask = 1. - smoothstep(-.8, .8, d);
    if (mask < .001) { fragColor = vec4(0); return; }
    vec2 normal = normalize(vec2(distanceToGlass(p+vec2(.7,0))-distanceToGlass(p-vec2(.7,0)),
                                 distanceToGlass(p+vec2(0,.7))-distanceToGlass(p-vec2(0,.7)))+vec2(.00001));
    float depth = max(-d,0.);
    float edge = exp(-depth / 18.);
    float band = sin(clamp(depth / 28., 0., 1.) * 3.14159265);
    vec2 delta = p - pointer;
    float distance = length(delta);
    float touch = exp(-distance / 100.);
    float wave = sin(distance * .055 - phase * 7.) * touch * pressed;
    vec2 lens = normal * (band * 12. + edge * 3.) * (1. + pressed * .3) * strength;
    lens += velocity * (edge * .07 + touch * .12) + wave * normalize(delta + vec2(.01)) * 5.;
    // The closest corner acts as a reservoir. The meniscus swells and recedes,
    // pushing the surrounding liquid back along both adjoining edges.
    vec2 side = sign(p - size * .5);
    vec2 corner = (side * .5 + .5) * size;
    vec2 local = (p - corner) * -side;
    float reach = min(min(size.x, size.y) * .44, mix(67., 204., step(1., strength)));
    float distanceFromCorner = length(local);
    float pulse = phase * .62 + dot(side, vec2(1.25, 2.1)) + 1.3;
    float pool = .5 + .5 * sin(pulse);
    float influence = 1. - smoothstep(.25, 1.45, distanceFromCorner / reach);
    float tide = sin(pulse - distanceFromCorner * .026);
    float mouth = reach * (.34 + .51 * pool + .075 * tide);
    float shape = sin(atan(local.y + .01, local.x + .01) * 5. + pulse);
    float front = (mouth - distanceFromCorner) / max(reach, 1.) + .058 * shape;
    float reservoir = smoothstep(-.09, .08, front);
    // Refract the desktop through the changing liquid surface as well as the glass rim.
    float refraction = exp(-abs(front) * 14.) - .55 * exp(-abs(front - .09) * 23.);
    lens += normalize(p - corner + vec2(.001)) * refraction * influence * 14.;
    float returnFlow = influence * (tide * .22 + .38 * pool);
    vec2 radial = normalize(local + vec2(.001));
    vec2 vortex = vec2(-radial.y, radial.x);
    vec2 current = (radial * returnFlow + vortex * (.18 * cos(pulse))) * reach * side;
    vec2 xy = (p + offset + lens - velocity * touch * 1.3 + current * influence) / 145.;
    float t = phase * .23;
    vec2 q = xy + vec2(.82*sin(xy.y*1.26 + t), .66*cos(xy.x*1.1 - t*.86));
    q += .31 * sin(q.yx * 2.1 + vec2(t*.84,-t*.7));
    float flow = sin(q.x*1.58 + t*.95) + cos(q.y*1.89 - t*.71)
               + .43*sin(q.x*2.62 + q.y*1.6 - t*1.28);
    float film = flow + wave * .36;
    // Keep one continuous current across the glass, attenuating it behind text.
    float reading = step(1., readingHeight) * (1. - smoothstep(readingHeight, readingHeight + 65., p.y));
    float interior = smoothstep(24., 97., depth) * (1. - reservoir);
    float volume = interior * (1. - .84 * reading);
    float channel = film + .27 * sin(q.y * 3.4 + q.x * 2.6 - t * .95);
    float stream = smoothstep(-.5, .4, channel) * (1. - smoothstep(.75, 1.72, channel));
    float surface = exp(-abs(channel - .28) * 8.) + .55 * exp(-abs(channel - 1.26) * 9.);
    float caustic = exp(-abs(channel - .41) * 23.);
    float wake = exp(-abs(channel - .10) * 7.);
    lens += volume * vec2(1., -.65) * (surface * 6. - wake * 4.);
    vec2 uv = clamp((offset + p + lens) / extent, vec2(.001), vec2(.999));
    vec3 scene = texture(source,uv).rgb;
    // Narrow surface ripples ride on a much wider body of liquid.
    float outer = exp(-depth / mix(21., 74., step(1., strength)));
    float width = 22. + 28. * (.5 + .5 * sin(film * 1.6)) + 16. * returnFlow;
    float lip = (width - depth) / 12.;
    float ribbon = smoothstep(-.55, .65, lip) * (.62 + .38 * sin(film + t));
    float mass = max(smoothstep(-.65, .64, film) * (.28 + .72 * outer), ribbon);
    mass = max(mass, reservoir * (.84 + .16 * pool));
    float meniscus = exp(-abs(lip) * 1.8) * (1. - reservoir);
    float crest = exp(-abs(front) * 19.) * influence;
    float ripple = exp(-abs(front + .12) * 27.) * influence * (.5 + .5*cos(pulse));
    float streak = exp(-abs(film - .47)*18.) * (.33 + .67 * outer);
    float bright = exp(-abs(film - 1.63)*10.) * (.25 + .75 * outer);
    float shimmer = .5 + .5*sin(5.7*q.x + 9.5*q.y + t*1.9);
    float rim = exp(-abs(depth-2.) / 2.1);
    float shade = dot(normal, normalize(vec2(-.6,-.8)));
    float rimLight = pow(max(0., shade),5.) * rim;
    float light = touch * (.36 + .85*pressed);
    float colorPhase = .47 + .083 * xy.x - .09 * xy.y + .065 * film + .05 * t;
    vec3 dye = spectrum(colorPhase);
    vec3 inner = spectrum(colorPhase + .16 + .045 * tide);
    vec3 water = mix(dye, inner, clamp(.22 + .37 * reservoir + .32 * ribbon, 0., 1.));
    // Suspended droplets drift at a different speed from the surface.
    vec2 cell = xy * 2.1 + vec2(.43*t, -.27*t);
    cell += .22 * sin(1.8*cell.yx + vec2(t, -t));
    vec2 tile = floor(cell);
    vec2 seed = fract(sin(vec2(dot(tile,vec2(31.7,108.3)),dot(tile,vec2(87.5,12.4))))*3731.3);
    vec2 droplet = fract(cell) - .5 - .19*sin(seed*6.28 + t);
    float dropletSize = .028 + .135*seed.x*seed.x;
    float bubble = length(droplet) - dropletSize;
    float halo = exp(-abs(bubble)*32.) * smoothstep(.46,.78,seed.y);
    float pearl = exp(-length(droplet + vec2(.38,.49)*dropletSize)*88.) * smoothstep(.46,.78,seed.y);
    float highlight = .44 * meniscus + .72 * crest + .24 * ripple + .46 * streak + .3 * bright;
    float shadow = exp(-abs(front - .085) * 22.) * influence;
    float thickness = smoothstep(.0, .24, front);
    float shine = highlight * (.62 + .38 * shimmer) + rimLight * .46 + .9 * pearl;
    float lightness = dot(scene, vec3(.21,.72,.07));
    vec3 base = mix(scene, vec3(.018,.033,.094), .22 + .61 * smoothstep(.14,.91,lightness));
    vec3 glass = mix(base, vec3(.015,.05,.14), .18 + .42 * mass);
    glass += water * (.09 + .82 * mass + .29 * light + .2 * wave);
    glass *= 1. - .34 * shadow + .14 * thickness;
    glass += inner * (.28 * halo + .34 * crest + .23 * rim);
    glass += vec3(.89,.96,1.) * (shine + .25 * halo);
    if (lightTheme > .5) {
        base = mix(scene, vec3(.89,.95,1.), .84);
        vec3 tint = mix(water, vec3(.04,.31,.82), .24);
        glass = mix(base, tint, clamp(.06 + .70 * mass + .15 * light, 0., .88));
        glass += vec3(.95,.99,1.) * (.63 * shine + .22 * halo);
        glass -= (.25 * meniscus + .28 * crest + .16 * shadow + .11 * rim) * (vec3(1.) - tint);
    }
    vec3 currentTint = mix(water, inner, .31 + .22 * cos(channel + t));
    if (lightTheme > .5) {
        glass = mix(glass, currentTint, volume * (.17 + .46 * stream + .16 * surface));
        glass -= (1. - currentTint) * (.21 * wake * volume);
        glass += vec3(.7,.84,1.) * volume * (.45 * caustic + .25 * halo);
    } else {
        glass += currentTint * volume * (.15 + .67 * stream + .27 * surface);
        glass *= 1. - .23 * wake * volume;
        glass += vec3(.69,.93,1.) * volume * (.61 * caustic + .42 * pearl);
    }
    float energy = .50 + .52 * outer + .34 * light + .38 * reservoir + .37 * volume;
    if (lightTheme > .5)
        energy = max(energy, .88);
    vec3 result = mix(scene, glass, clamp(pigment * energy,0.,1.));
    result = mix(result, lightTheme > .5 ? vec3(.97,.98,1.) : vec3(.025,.05,.12),
                 shadeBase * (1. - .76 * max(outer, reservoir)));
    vec3 paper = lightTheme > .5 ? vec3(.98,.99,1.) : vec3(.096,.13,.18);
    result = mix(result, paper, reading * .67);
    result += rim * (.18 + .12 * shimmer) * dye;
    result += vec3(.67,.82,.93) * rimLight * .25;
    fragColor = vec4(clamp(result, 0., 1.) * mask, mask) * qt_Opacity;
}
