// SPDX-License-Identifier: Apache-2.0
// Copyright Contributors to the Moonray Project

/// @file "ND_heighttonormal_vector3.ispc"

#include "attributes.isph"

#include <moonray/rendering/shading/ispc/MapApi.isph>

struct ND_heighttonormal_vector3 {
    uniform int stKey;
    uniform int uvKey;
    uniform bool disableMode;
};
ISPC_UTIL_EXPORT_UNIFORM_STRUCT_TO_HEADER(ND_heighttonormal_vector3);

// Gaffer : see ND_heighttonormal_vector3.cc.
static Color
sample(const uniform Map *            uniform  map,
             uniform ShadingTLState * uniform  tls,
       const varying State &                   state)
{
    const uniform ND_heighttonormal_vector3* uniform me = MAP_GET_ISPC_CPTR(ND_heighttonormal_vector3, map);

    if (me->disableMode) {
        return Color_ctor(0.5f, 0.5f, 1.0f);
    }

    const varying Vec2f dStdx = Vec2f_ctor(getdSdx(state), getdTdx(state));
    const varying Vec2f dStdy = Vec2f_ctor(getdSdy(state), getdTdy(state));

    const varying float height = evalInAttr(map, tls, state);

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
    const varying float heightX = evalInAttr(map, tls, shifted);

    shifted.mSt = state.mSt + dStdy;
    shifted.mP = state.mP + getdPdy(state);
    for (uniform int i = 0; i < 2; ++i) {
        if (texcoords[i] != NULL) {
            texcoords[i][0] = original[i].x + dStdy.x;
            texcoords[i][1] = original[i].y + dStdy.y;
        }
    }
    const varying float heightY = evalInAttr(map, tls, shifted);

    for (uniform int i = 0; i < 2; ++i) {
        if (texcoords[i] != NULL) {
            texcoords[i][0] = original[i].x;
            texcoords[i][1] = original[i].y;
        }
    }

    // Scale factor for parity with traditional Sobel filtering.
    const varying float scale = evalScaleAttr(map, tls, state) / 16.0f;
    const varying Vec3f tangent = Vec3f_ctor(dStdx.x, dStdx.y, (heightX - height) * scale);
    const varying Vec3f bitangent = Vec3f_ctor(dStdy.x, dStdy.y, (heightY - height) * scale);
    varying Vec3f n = cross(tangent, bitangent);

    // Handle invalid and mirrored texture coordinates.
    const uniform float eps = 1.1920929e-7f;
    if (dot(n, n) < eps * eps) {
        n = Vec3f_ctor(0.0f, 0.0f, 1.0f);
    } else if (n.z < 0.0f) {
        n = neg(n);
    }

    const varying Vec3f outValue = normalize(n) * 0.5f + Vec3f_ctor(0.5f);
    return Color_ctor(outValue.x, outValue.y, outValue.z);
}

DEFINE_MAP_SHADER(ND_heighttonormal_vector3, sample)
