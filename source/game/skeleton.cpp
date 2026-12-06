#include "t6club/game/skeleton.hpp"

namespace T6::game {

void Skeleton::finalize() {
    bind_position.assign(joints.size(), {});
    bind_rotation.assign(joints.size(), base::Mat3::identity());
    for (std::size_t i = 0; i < joints.size(); ++i) {
        const Joint& joint = joints[i];
        if (joint.parent < 0) {
            bind_position[i] = joint.offset;
            bind_rotation[i] = joint.rotation;
        } else {
            const auto parent = static_cast<std::size_t>(joint.parent);
            bind_position[i] = bind_position[parent] + bind_rotation[parent] * joint.offset;
            bind_rotation[i] = bind_rotation[parent] * joint.rotation;
        }
    }
}

int Skeleton::find(std::string_view name) const {
    for (std::size_t i = 0; i < joints.size(); ++i) {
        if (joints[i].name == name) return static_cast<int>(i);
    }
    return -1;
}

}
