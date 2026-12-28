#ifndef SCALAR_SURFACE_SAMPLE
#define SCALAR_SURFACE_SAMPLE texture2D
#endif

vec4 heightScalesAt(vec2 coordinate) {
    return SCALAR_SURFACE_SAMPLE(scalarTexture, coordinate);
}

vec3 paletteColour(float value) {
    if (paletteKind == 1) {
        float paletteX = (floor(value * 511.0 + 0.5) + 0.5) / 512.0;
        return SCALAR_SURFACE_SAMPLE(scalarPaletteTexture, vec2(paletteX, 0.25)).rgb;
    }

    if (paletteKind == 3) {
        float paletteX = (floor(value * 511.0 + 0.5) + 0.5) / 512.0;
        return SCALAR_SURFACE_SAMPLE(scalarPaletteTexture, vec2(paletteX, 0.75)).rgb;
    }

    if (paletteKind == 4) {
        return vec3(value);
    }
    if (paletteKind == 0) {
        if (value < signedPalettePositions[1]) {
            return mix(signedPalette[0], signedPalette[1],
                    smoothstep(signedPalettePositions[0], signedPalettePositions[1], value));
        }
        if (value < signedPalettePositions[2]) {
            return mix(signedPalette[1], signedPalette[2],
                    smoothstep(signedPalettePositions[1], signedPalettePositions[2], value));
        }
        if (value < signedPalettePositions[3]) {
            return mix(signedPalette[2], signedPalette[3],
                    smoothstep(signedPalettePositions[2], signedPalettePositions[3], value));
        }
        if (value < signedPalettePositions[4]) {
            return mix(signedPalette[3], signedPalette[4],
                    smoothstep(signedPalettePositions[3], signedPalettePositions[4], value));
        }
        if (value < signedPalettePositions[5]) {
            return mix(signedPalette[4], signedPalette[5],
                    smoothstep(signedPalettePositions[4], signedPalettePositions[5], value));
        }
        if (value < signedPalettePositions[6]) {
            return mix(signedPalette[5], signedPalette[6],
                    smoothstep(signedPalettePositions[5], signedPalettePositions[6], value));
        }
        if (value < signedPalettePositions[7]) {
            return mix(signedPalette[6], signedPalette[7],
                    smoothstep(signedPalettePositions[6], signedPalettePositions[7], value));
        }
        return mix(signedPalette[7], signedPalette[8],
                smoothstep(signedPalettePositions[7], signedPalettePositions[8], value));
    }

    float magnitude = value < 0.5 ? 1.0 - 2.0 * value : 2.0 * value - 1.0;
    float amount = magnitude * (2.0 - magnitude);
    return value < 0.5
            ? mix(neutralAnchor, negativeAnchor, amount)
            : mix(neutralAnchor, positiveAnchor, amount);
}

vec3 srgbToLinear(vec3 colour) {
    vec3 low = colour / 12.92;
    vec3 high = pow((colour + 0.055) / 1.055, vec3(2.4));
    return mix(low, high, step(vec3(0.04045), colour));
}

vec3 linearToSrgb(vec3 colour) {
    colour = clamp(colour, 0.0, 1.0);
    vec3 low = 12.92 * colour;
    vec3 high = 1.055 * pow(colour, vec3(1.0 / 2.4)) - 0.055;
    return mix(low, high, step(vec3(0.0031308), colour));
}

vec3 pearlColour(float value) {
    float magnitude = smoothstep(0.0, 1.0, abs(value - 0.5) * 2.0);
    vec3 semantic = value < 0.5 ? negativePearlTint : positivePearlTint;
    return mix(neutralPearlTint, semantic, magnitude);
}

vec3 directionalDetailColourLinear(vec2 gradient) {
    const float sine60 = 0.8660254;
    vec3 projection = vec3(
            gradient.x,
            0.5 * gradient.x + sine60 * gradient.y,
            -0.5 * gradient.x + sine60 * gradient.y);
    vec3 weights = projection * projection;
    weights *= weights;
    float totalWeight = max(1.e-20, weights.x + weights.y + weights.z);
    return (
            srgbToLinear(directionalDetailColours[0]) * weights.x
            + srgbToLinear(directionalDetailColours[1]) * weights.y
            + srgbToLinear(directionalDetailColours[2]) * weights.z)
            / totalWeight;
}

float saturatingDetailResponse(float value, float knee) {
    float positiveValue = max(0.0, value);
    return positiveValue / max(0.000001, positiveValue + knee);
}

vec4 scalarSurfaceColour(vec2 coordinate) {
    vec4 centreScales = heightScalesAt(coordinate);
    if (reliefKind >= 4) {
        return centreScales;
    }
    float centre = centreScales.r;
    vec3 base = floor(paletteColour(centre) * 255.0 + 0.5) / 255.0;
    float opacityValue = opacityPower == 2 ? centre * centre : centre;
    float surfaceOpacity = opacityValueScale > 0.0
            ? min(opacity, opacityValueScale * opacityValue)
            : opacity;

    if (reliefKind == 2) {
        return vec4(base, surfaceOpacity);
    }

    float leftCoordinate = coordinate.y < textureStep.y
            ? coordinate.y : coordinate.y - textureStep.y;
    float rightCoordinate = coordinate.y > 1.0 - textureStep.y
            ? coordinate.y : coordinate.y + textureStep.y;
    float lowerCoordinate = coordinate.x < textureStep.x
            ? coordinate.x : coordinate.x - textureStep.x;
    float upperCoordinate = coordinate.x > 1.0 - textureStep.x
            ? coordinate.x : coordinate.x + textureStep.x;
    vec4 left = heightScalesAt(vec2(coordinate.x, leftCoordinate));
    vec4 right = heightScalesAt(vec2(coordinate.x, rightCoordinate));
    vec4 lower = heightScalesAt(vec2(lowerCoordinate, coordinate.y));
    vec4 upper = heightScalesAt(vec2(upperCoordinate, coordinate.y));
    float xDistance = (rightCoordinate - leftCoordinate)
            * textureToDomainScale.y * surfaceAspectRatio;
    float yDistance = (upperCoordinate - lowerCoordinate)
            * textureToDomainScale.x;
    vec4 gradientX = (right - left) / xDistance;
    vec4 gradientY = (upper - lower) / yDistance;
    vec3 light = normalize(lightDirection);

    if (reliefKind == 0 || reliefKind == 3) {
        vec2 detailGradient = vec2(
                gradientX.r - gradientX.g,
                gradientY.r - gradientY.g);
        if (reliefKind == 3) {
            detailGradient = vec2(gradientX.g - gradientX.b, gradientY.g - gradientY.b);
        }
        float boundaryX = smoothstep(
                detailBoundaryStart.x,
                detailBoundaryEnd.x,
                min(coordinate.x, 1.0 - coordinate.x));
        float boundaryY = smoothstep(
                detailBoundaryStart.y,
                detailBoundaryEnd.y,
                min(coordinate.y, 1.0 - coordinate.y));
        float boundaryFade = min(boundaryX, boundaryY);
        if (reliefKind == 3) {
            float projected = -shadedSlopeScale * boundaryFade * dot(detailGradient, light.xy);
            float response = projected / (1.0 + abs(projected));
            float facing = max(0.0, response);
            float illumination = 1.0
                    + shadedHighlightStrength * facing * facing * facing
                    + shadedShadowStrength * min(0.0, response);
            vec3 colour = srgbToLinear(base);
            float peak = max(0.000001, max(colour.r, max(colour.g, colour.b)));
            colour *= min(illumination, 1.0 / peak);
            float detail = saturatingDetailResponse(abs(centreScales.g - centreScales.b), detailEnergyKnee);
            float semantic = smoothstep(0.0, 1.0, abs(centre - 0.5) * 2.0);
            vec3 tint = srgbToLinear(centre < 0.5 ? negativeEdgeTint : positiveEdgeTint);
            colour = mix(colour, tint, edgeTintStrength * facing * detail * semantic);
            return vec4(linearToSrgb(colour), surfaceOpacity);
        }
        vec3 detailNormal = normalize(vec3(-detailGradient * detailReliefScale, 1.0));
        float emboss = clamp(
                (dot(detailNormal, light) - light.z) / max(embossLimit, 0.000001),
                -1.0,
                1.0) * boundaryFade;
        vec3 colour = srgbToLinear(base) * (1.0 + embossStrength * emboss);
        float gradientEnergy = dot(detailGradient, detailGradient);
        float gradientResponse = saturatingDetailResponse(
                gradientEnergy,
                detailGradientKnee * detailGradientKnee);
        float detailResponse = saturatingDetailResponse(
                abs(centreScales.r - centreScales.g),
                detailEnergyKnee);
        float semanticMagnitude = smoothstep(
                neutralAccentWidth,
                1.0,
                abs(2.0 * centre - 1.0));
        bool directionalDetail = detailColourKind == 1;
        if (directionalDetail) {
            semanticMagnitude = 1.0;
        }
        float slopeWeight = directionalDetail
                ? gradientResponse
                : 0.35 + 0.65 * gradientResponse;
        float edgeAmount = detailResponse * slopeWeight * semanticMagnitude
                * edgeTintStrength * boundaryFade;
        vec3 edgeTintLinear = directionalDetail
                ? directionalDetailColourLinear(detailGradient)
                : srgbToLinear(centre < 0.5 ? negativeEdgeTint : positiveEdgeTint);
        colour = mix(colour, edgeTintLinear, edgeAmount);
        return vec4(linearToSrgb(colour), surfaceOpacity);
    }

    vec3 halfVector = normalize(light + vec3(0.0, 0.0, 1.0));
    vec3 normal0 = normalize(vec3(-vec2(gradientX.r, gradientY.r) * reliefScale, 1.0));
    vec3 normal1 = normalize(vec3(-vec2(gradientX.g, gradientY.g) * reliefScale, 1.0));
    vec3 normal2 = normalize(vec3(-vec2(gradientX.b, gradientY.b) * reliefScale, 1.0));
    vec3 normal3 = normalize(vec3(-vec2(gradientX.a, gradientY.a) * reliefScale, 1.0));
    vec4 diffuse = max(vec4(
            dot(normal0, light),
            dot(normal1, light),
            dot(normal2, light),
            dot(normal3, light)), 0.0);
    float hillshade = dot(diffuse, hillshadeWeights);
    float specular = pow(max(dot(normal2, halfVector), 0.0), float(specularPower));
    vec3 cavity = max(
            centreScales.gba - centreScales.rrr - obscuranceBiases,
            vec3(0.0));
    float obscurance = clamp(obscuranceScale * dot(cavity, hillshadeWeights.gba), 0.0, 1.0);
    float exposure = clamp(exposureScale
            * max(centreScales.r - centreScales.b - exposureBias, 0.0), 0.0, 1.0);
    vec3 colour = srgbToLinear(base);
    float illumination = max(0.16,
            ambientStrength + diffuseStrength * hillshade
                    - obscuranceStrength * obscurance
                    + exposureStrength * exposure);
    colour *= illumination;
    vec3 highlight = mix(srgbToLinear(base), srgbToLinear(pearlColour(centre)),
            pearlTintStrength);
    float highlightAmount = specularStrength * specular
            + exposureStrength * pearlTintStrength * exposure;
    colour = mix(colour, highlight, clamp(highlightAmount, 0.0, 1.0));
    return vec4(linearToSrgb(colour), surfaceOpacity);
}
