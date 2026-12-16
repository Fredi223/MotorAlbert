#include "JsonHelpers.h"

using json = nlohmann::json;

json Vec3ToJson(const glm::vec3& v)
{
    return json::array({ v.x, v.y, v.z });
}

glm::vec3 Vec3FromJson(const json& j, const glm::vec3& fallback)
{
    if (!j.is_array() || j.size() != 3) return fallback;
    return glm::vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
}

json QuatToJson(const glm::quat& q)
{
    return json::array({ q.x, q.y, q.z, q.w });
}

glm::quat QuatFromJson(const json& j, const glm::quat& fallback)
{
    if (!j.is_array() || j.size() != 4) return fallback;
    // glm::quat se construye como (w, x, y, z).
    const glm::quat q(j[3].get<float>(), j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
    const float len = glm::length(q);
    return len > 1e-6f ? q / len : fallback;   // un cuaternion editado a mano puede no ser unitario
}
