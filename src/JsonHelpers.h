#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

// Funciones para guardar en JSON los tipos que se repiten al serializar (diapositiva Serializacion:
// "Generate a function to save common data structures"). Leer un valor que no es un numero lanza una
// excepcion: SceneSerializer::FromJson la recoge y no carga la escena.

nlohmann::json Vec3ToJson(const glm::vec3& v);
// fallback si j no es un array de 3 elementos.
glm::vec3 Vec3FromJson(const nlohmann::json& j, const glm::vec3& fallback);

// Cuaternion como [x, y, z, w], igual que el ejemplo de escena de la diapositiva.
nlohmann::json QuatToJson(const glm::quat& q);
glm::quat QuatFromJson(const nlohmann::json& j, const glm::quat& fallback);
