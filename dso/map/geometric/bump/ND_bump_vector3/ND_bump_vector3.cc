// SPDX-License-Identifier: Apache-2.0
// Copyright Contributors to the Moonray Project

/// @file ND_bump_vector3.cc

#include "attributes.cc"
#include "ND_bump_vector3_ispc_stubs.h"

#include <moonray/rendering/shading/Intersection.h>
#include <moonray/rendering/shading/MapApi.h>

#include <limits>
using namespace scene_rdl2::math;
using namespace scene_rdl2::rdl2;

RDL2_DSO_CLASS_BEGIN(ND_bump_vector3, Map)
public:
    ND_bump_vector3(SceneClass const &sceneClass, std::string const &name);
    void update();

private:
    static void sample(const Map *self, moonray::shading::TLState *tls,
                       const moonray::shading::State &state, Color *sample);
    ispc::ND_bump_vector3 mIspc;

RDL2_DSO_CLASS_END(ND_bump_vector3)

ND_bump_vector3::ND_bump_vector3(const SceneClass& sceneClass,
        const std::string& name) :
    Parent(sceneClass, name)
{
    mSampleFunc = ND_bump_vector3::sample;
    mSampleFuncv = (SampleFuncv) ispc::ND_bump_vector3_getSampleFunc();
}

void
ND_bump_vector3::update()
{
    // The primitive attributes the texcoord node reads before st.
    mIspc.stKey = moonray::shading::TypedAttributeKey<Vec2f>("st");
    mIspc.uvKey = moonray::shading::TypedAttributeKey<Vec2f>("uv");
    mIspc.normalUseDefault = (!getBinding(normalAttr) && isDefault(normalAttr));
    mIspc.tangentUseDefault = (!getBinding(tangentAttr) && isDefault(tangentAttr));
    mIspc.bitangentUseDefault = (!getBinding(bitangentAttr) && isDefault(bitangentAttr));
    mIspc.disableMode = (get(disableAttr) || (getenv("DISABLE_MATERIALX_STUBS") != nullptr));
}

// Gaffer : MaterialX's bump is heighttonormal followed by normalmap (see
// NG_bump_vector3 in stdlib_ng.mtlx). The height's derivatives are found
// as in ND_heighttonormal_vector3.cc.
void
ND_bump_vector3::sample(const Map* self, moonray::shading::TLState *tls,
                 const moonray::shading::State& state, Color* sample)
{
    const ND_bump_vector3* me = static_cast<const ND_bump_vector3*>(self);

    Vec3f N;
    if (me->mIspc.normalUseDefault) {
        N = normalize(state.getN());
    } else {
        N = evalVec3f(me, normalAttr, tls, state);
    }

    if (me->mIspc.disableMode) {
        *sample = Color(N.x, N.y, N.z);
        return;
    }

    const moonray::shading::Intersection &isect = *state.getIntersection();
    const Vec2f st = isect.getSt();
    const Vec3f P = isect.getP();
    const Vec2f dStdx(isect.getdSdx(), isect.getdTdx());
    const Vec2f dStdy(isect.getdSdy(), isect.getdTdy());

    const float height = evalFloat(me, heightAttr, tls, state);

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
    const float heightX = evalFloat(me, heightAttr, tls, shiftedState);

    moveTo(dStdy, state.getdPdy());
    const float heightY = evalFloat(me, heightAttr, tls, shiftedState);

    moveTo(Vec2f(0.0f), Vec3f(0.0f));

    // heighttonormal, with its default scale of 1.
    const Vec3f tangentFrame(dStdx.x, dStdx.y, (heightX - height) / 16.0f);
    const Vec3f bitangentFrame(dStdy.x, dStdy.y, (heightY - height) / 16.0f);
    Vec3f n = cross(tangentFrame, bitangentFrame);
    const float eps = std::numeric_limits<float>::epsilon();
    if (dot(n, n) < eps * eps) {
        n = Vec3f(0.0f, 0.0f, 1.0f);
    } else if (n.z < 0.0f) {
        n = -n;
    }
    n = normalize(n);

    // normalmap, as ND_normalmap_float does.
    const float scale = evalFloat(me, scaleAttr, tls, state);

    Vec3f T;
    if (me->mIspc.tangentUseDefault) {
        T = normalize(state.getdPds());
    } else {
        T = evalVec3f(me, tangentAttr, tls, state);
    }

    Vec3f B;
    if (me->mIspc.bitangentUseDefault) {
        B = normalize(cross(T, N));
    } else {
        B = evalVec3f(me, bitangentAttr, tls, state);
    }

    const Vec3f outValue = normalize(T * scale * n.x + B * scale * n.y + N * n.z);
    *sample = Color(outValue.x, outValue.y, outValue.z);
}
