// SPDX-License-Identifier: Apache-2.0
// Copyright Contributors to the Moonray Project

/// @file "ND_bump_vector3.ispc"

#include "attributes.isph"

#include <moonray/rendering/shading/ispc/MapApi.isph>

struct ND_bump_vector3 {
    uniform int stKey;
    uniform int uvKey;
    uniform bool normalUseDefault;
    uniform bool tangentUseDefault;
    uniform bool bitangentUseDefault;
    uniform bool disableMode;
};
ISPC_UTIL_EXPORT_UNIFORM_STRUCT_TO_HEADER(ND_bump_vector3);

// Gaffer : see ND_bump_vector3.cc.
static Color
sample(const uniform Map *            uniform  map,
             uniform ShadingTLState * uniform  tls,
       const varying State &                   state)
{
    const uniform ND_bump_vector3* uniform me = MAP_GET_ISPC_CPTR(ND_bump_vector3, map);

    varying Vec3f N;
    if (me->normalUseDefault) {
        N = normalize(getN(state));
    } else {
        N = evalNormalAttr(map, tls, state);
    }

    if (me->disableMode) {
        return Color_ctor(N.x, N.y, N.z);
    }

    const varying Vec2f dStdx = Vec2f_ctor(getdSdx(state), getdTdx(state));
    const varying Vec2f dStdy = Vec2f_ctor(getdSdy(state), getdTdy(state));

    const varying float height = evalHeightAttr(map, tls, state);

    // The "st" and "uv" primitive attributes are moved as st is, in the attribute
    // data the copy shares with `state`, and put back afterwards.
    varying State shifted = state;
    uniform float * varying texcoords[2];
    varying Vec2f original[2];
    const uniform int keys[2] = { me->stKey, me->uvKey };
    for (uniform int i = 0; i < 2; ++i) {
        texcoords[i] = (uniform float * varying)getAttributeLocation(asAnIntersection(state), keys[i]);
        if (texcoords[i] != NULL) {
            original[i] = Vec2f_ctor(texcoords[i][0], texcoords[i][1]);
        }
    }

    shifted.mSt = state.mSt + dStdx;
    shifted.mP = state.mP + getdPdx(state);
    for (uniform int i = 0; i < 2; ++i) {
        if (texcoords[i] != NULL) {
            texcoords[i][0] = original[i].x + dStdx.x;
            texcoords[i][1] = original[i].y + dStdx.y;
        }
    }
    const varying float heightX = evalHeightAttr(map, tls, shifted);

    shifted.mSt = state.mSt + dStdy;
    shifted.mP = state.mP + getdPdy(state);
    for (uniform int i = 0; i < 2; ++i) {
        if (texcoords[i] != NULL) {
            texcoords[i][0] = original[i].x + dStdy.x;
            texcoords[i][1] = original[i].y + dStdy.y;
        }
    }
    const varying float heightY = evalHeightAttr(map, tls, shifted);

    for (uniform int i = 0; i < 2; ++i) {
        if (texcoords[i] != NULL) {
            texcoords[i][0] = original[i].x;
            texcoords[i][1] = original[i].y;
        }
    }

    // heighttonormal, with its default scale of 1.
    const varying Vec3f tangentFrame = Vec3f_ctor(dStdx.x, dStdx.y, (heightX - height) / 16.0f);
    const varying Vec3f bitangentFrame = Vec3f_ctor(dStdy.x, dStdy.y, (heightY - height) / 16.0f);
    varying Vec3f n = cross(tangentFrame, bitangentFrame);
    const uniform float eps = 1.1920929e-7f;
    if (dot(n, n) < eps * eps) {
        n = Vec3f_ctor(0.0f, 0.0f, 1.0f);
    } else if (n.z < 0.0f) {
        n = neg(n);
    }
    n = normalize(n);

    // normalmap, as ND_normalmap_float does.
    const varying float scale = evalScaleAttr(map, tls, state);

    varying Vec3f T;
    if (me->tangentUseDefault) {
        T = normalize(getdPds(state));
    } else {
        T = evalTangentAttr(map, tls, state);
    }

    varying Vec3f B;
    if (me->bitangentUseDefault) {
        B = normalize(cross(N, T));
    } else {
        B = evalBitangentAttr(map, tls, state);
    }

    const varying Vec3f outValue = normalize(T * scale * n.x + B * scale * n.y + N * n.z);
    return Color_ctor(outValue.x, outValue.y, outValue.z);
}

DEFINE_MAP_SHADER(ND_bump_vector3, sample)
