// SPDX-License-Identifier: Apache-2.0
// Copyright Contributors to the Moonray Project

/// @file ND_heighttonormal_vector3.cc

#include "attributes.cc"
#include "ND_heighttonormal_vector3_ispc_stubs.h"

#include <moonray/rendering/shading/Intersection.h>
#include <moonray/rendering/shading/MapApi.h>

#include <limits>
using namespace scene_rdl2::math;
using namespace scene_rdl2::rdl2;

RDL2_DSO_CLASS_BEGIN(ND_heighttonormal_vector3, Map)
public:
    ND_heighttonormal_vector3(SceneClass const &sceneClass, std::string const &name);
    void update();

private:
    static void sample(const Map *self, moonray::shading::TLState *tls,
                       const moonray::shading::State &state, Color *sample);
    ispc::ND_heighttonormal_vector3 mIspc;

RDL2_DSO_CLASS_END(ND_heighttonormal_vector3)

ND_heighttonormal_vector3::ND_heighttonormal_vector3(const SceneClass& sceneClass,
        const std::string& name) :
    Parent(sceneClass, name)
{
    mSampleFunc = ND_heighttonormal_vector3::sample;
    mSampleFuncv = (SampleFuncv) ispc::ND_heighttonormal_vector3_getSampleFunc();
}

void
ND_heighttonormal_vector3::update()
{
    // The primitive attributes the texcoord node reads before st.
    mIspc.stKey = moonray::shading::TypedAttributeKey<Vec2f>("st");
    mIspc.uvKey = moonray::shading::TypedAttributeKey<Vec2f>("uv");
    mIspc.disableMode = (get(disableAttr) || (getenv("DISABLE_MATERIALX_STUBS") != nullptr));
}

// Gaffer : MaterialX computes the normal from the screen-space derivatives
// of `in` and of the texture coordinates (see mx_heighttonormal_vector3.osl).
// MoonRay has no derivatives of bound values, so `in` is evaluated again one
// pixel footprint away in x and in y, with st and P moved by their derivatives.
// The texture coordinates are st (what the texcoord node reads when the
// geometry has no "st" or "uv" primitive attribute).
void
ND_heighttonormal_vector3::sample(const Map* self, moonray::shading::TLState *tls,
                 const moonray::shading::State& state, Color* sample)
{
    const ND_heighttonormal_vector3* me = static_cast<const ND_heighttonormal_vector3*>(self);

    if (me->mIspc.disableMode) {
        *sample = Color(0.5f, 0.5f, 1.0f);
        return;
    }

    const moonray::shading::Intersection &isect = *state.getIntersection();
    const Vec2f st = isect.getSt();
    const Vec3f P = isect.getP();
    const Vec2f dStdx(isect.getdSdx(), isect.getdTdx());
    const Vec2f dStdy(isect.getdSdy(), isect.getdTdy());

    const float height = evalFloat(me, inAttr, tls, state);

    // The "st" and "uv" primitive attributes are moved as st is, in the attribute
    // data the copy shares with `state`, and put back afterwards.
    moonray::shading::Intersection shifted = isect;
    const moonray::shading::State shiftedState(&shifted);
    const moonray::shading::TypedAttributeKey<Vec2f> texcoordKeys[2] = {
        moonray::shading::TypedAttributeKey<Vec2f>(me->mIspc.stKey),
        moonray::shading::TypedAttributeKey<Vec2f>(me->mIspc.uvKey)
    };
    Vec2f texcoords[2];
    bool provided[2];
    for (int i = 0; i < 2; ++i) {
        provided[i] = isect.isProvided(texcoordKeys[i]);
        if (provided[i]) {
            texcoords[i] = isect.getAttribute(texcoordKeys[i]);
        }
    }
    auto moveTo = [&](const Vec2f &offset, const Vec3f &dP) {
        shifted.setSt(st + offset);
        shifted.setP(P + dP);
        for (int i = 0; i < 2; ++i) {
            if (provided[i]) {
                shifted.setAttribute(texcoordKeys[i], texcoords[i] + offset);
            }
        }
    };

    moveTo(dStdx, state.getdPdx());
    const float heightX = evalFloat(me, inAttr, tls, shiftedState);

    moveTo(dStdy, state.getdPdy());
    const float heightY = evalFloat(me, inAttr, tls, shiftedState);

    moveTo(Vec2f(0.0f), Vec3f(0.0f));

    // Scale factor for parity with traditional Sobel filtering.
    const float scale = evalFloat(me, scaleAttr, tls, state) / 16.0f;
    const Vec3f tangent(dStdx.x, dStdx.y, (heightX - height) * scale);
    const Vec3f bitangent(dStdy.x, dStdy.y, (heightY - height) * scale);
    Vec3f n = cross(tangent, bitangent);

    // Handle invalid and mirrored texture coordinates.
    const float eps = std::numeric_limits<float>::epsilon();
    if (dot(n, n) < eps * eps) {
        n = Vec3f(0.0f, 0.0f, 1.0f);
    } else if (n.z < 0.0f) {
        n = -n;
    }

    const Vec3f outValue = normalize(n) * 0.5f + Vec3f(0.5f);
    *sample = Color(outValue.x, outValue.y, outValue.z);
}
