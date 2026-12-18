// SPDX-License-Identifier: Apache-2.0
// Copyright Contributors to the Moonray Project

/// @file ND_viewdirection_vector3.cc

// MaterialX `viewdirection` : the direction from the viewer to the shading
// point, the opposite of MoonRay's `Wo`. Model space is taken as object space.

#include "attributes.cc"
#include "ND_viewdirection_vector3_ispc_stubs.h"

#include <moonray/rendering/shading/MapApi.h>
using namespace scene_rdl2::math;
using namespace scene_rdl2::rdl2;

RDL2_DSO_CLASS_BEGIN(ND_viewdirection_vector3, Map)
public:
    ND_viewdirection_vector3(SceneClass const &sceneClass, std::string const &name);
    void update();

private:
    static void sample(const Map *self, moonray::shading::TLState *tls,
                       const moonray::shading::State &state, Color *sample);
    ispc::ND_viewdirection_vector3 mIspc;

    std::unique_ptr<moonray::shading::Xform> mXform;

RDL2_DSO_CLASS_END(ND_viewdirection_vector3)

ND_viewdirection_vector3::ND_viewdirection_vector3(const SceneClass& sceneClass,
        const std::string& name) :
    Parent(sceneClass, name)
{
    mSampleFunc = ND_viewdirection_vector3::sample;
    mSampleFuncv = (SampleFuncv) ispc::ND_viewdirection_vector3_getSampleFunc();
}

void
ND_viewdirection_vector3::update()
{
    mXform = std::make_unique<moonray::shading::Xform>(this);
    mIspc.mXform = mXform->getIspcXform();
}

void
ND_viewdirection_vector3::sample(const Map* self, moonray::shading::TLState *tls,
                 const moonray::shading::State& state, Color* sample)
{
    const ND_viewdirection_vector3* me = static_cast<const ND_viewdirection_vector3*>(self);

    Vec3f outValue = -normalize(state.getWo());
    const int space = me->get(spaceAttr) == 2 ? ispc::SHADING_SPACE_WORLD : ispc::SHADING_SPACE_OBJECT;
    outValue = normalize(me->mXform->transformVector(ispc::SHADING_SPACE_RENDER, space, state, outValue));
    *sample = Color(outValue.x, outValue.y, outValue.z);
}
