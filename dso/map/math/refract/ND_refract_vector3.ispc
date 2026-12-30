// SPDX-License-Identifier: Apache-2.0
// Copyright Contributors to the Moonray Project

/// @file "ND_refract_vector3.ispc"

#include "attributes.isph"

#include <moonray/rendering/shading/ispc/MapApi.isph>

struct ND_refract_vector3 {
    uniform bool disableMode;
    uniform bool mNormalUseDefault;
};
ISPC_UTIL_EXPORT_UNIFORM_STRUCT_TO_HEADER(ND_refract_vector3);

static Color
sample(const uniform Map *            uniform  map,
             uniform ShadingTLState * uniform  tls,
       const varying State &                   state)
{
    const uniform ND_refract_vector3* uniform me = MAP_GET_ISPC_CPTR(ND_refract_vector3, map);

    varying Vec3f inValue;
    inValue = evalInAttr(map, tls, state);

    varying Vec3f normalValue;
    if (me->mNormalUseDefault) {
        normalValue = getN(state);
    } else {
        normalValue = evalNormalAttr(map, tls, state);
    }

    varying float iorValue;
    iorValue = evalIorAttr(map, tls, state);

    varying Vec3f outValue;
    if (me->disableMode) {
        outValue = inValue;
    } else {
        // MaterialX's formula, where ior is already the ratio of the two indices
        // of refraction, and total internal reflection gives a zero vector
        varying float NdotI = dot(inValue, normalValue);
        varying float k = 1.0f - iorValue * iorValue * (1.0f - NdotI * NdotI);
        if (k < 0.0f) {
            outValue = Vec3f_ctor(0.0f, 0.0f, 0.0f);
        } else {
            outValue = iorValue * inValue - (iorValue * NdotI + sqrt(k)) * normalValue;
        }
    }
    return Color_ctor(outValue.x, outValue.y, outValue.z);
}

DEFINE_MAP_SHADER(ND_refract_vector3, sample)
