// SPDX-License-Identifier: Apache-2.0
// Copyright Contributors to the Moonray Project

/// @file "ND_viewdirection_vector3.ispc"

#include "attributes.isph"

#include <moonray/rendering/shading/ispc/MapApi.isph>

struct ND_viewdirection_vector3 {
    const uniform Xform * uniform mXform;
};
ISPC_UTIL_EXPORT_UNIFORM_STRUCT_TO_HEADER(ND_viewdirection_vector3);

static Color
sample(const uniform Map *            uniform  map,
             uniform ShadingTLState * uniform  tls,
       const varying State &                   state)
{
    const uniform ND_viewdirection_vector3* uniform me = MAP_GET_ISPC_CPTR(ND_viewdirection_vector3, map);

    const uniform int space = getSpaceAttr(map) == 2 ? SHADING_SPACE_WORLD : SHADING_SPACE_OBJECT;
    varying Vec3f outValue = neg(normalize(getWo(state)));
    outValue = normalize(transformVector(me->mXform, SHADING_SPACE_RENDER, space, state, outValue));
    return Color_ctor(outValue.x, outValue.y, outValue.z);
}

DEFINE_MAP_SHADER(ND_viewdirection_vector3, sample)
