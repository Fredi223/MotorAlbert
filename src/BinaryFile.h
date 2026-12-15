#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

// Ayudas para los archivos binarios de Library/ (los usan los importadores en su Save y su Load).
// Todos empiezan con una cabecera: identificador de 4 letras + version.
//
// Guardar: se escribe todo en un buffer en orden (Put avanza el final) y se vuelca de una vez.
// Cargar: es el espejo, se lee en el mismo orden con un cursor que avanza en cada Get.

// Lee un archivo entero a memoria. La ruta es UTF-8 (asi funciona con tildes en Windows, donde
// fopen interpreta las rutas en la codificacion ANSI).
bool ReadWholeFile(const std::string& utf8Path, std::vector<uint8_t>& out);

// Las 4 letras de la cabecera como un entero.
constexpr uint32_t FileMagic(const char (&s)[5])
{
    return uint32_t(uint8_t(s[0])) | uint32_t(uint8_t(s[1])) << 8 | uint32_t(uint8_t(s[2])) << 16 | uint32_t(uint8_t(s[3])) << 24;
}

struct BinaryWriter
{
    std::vector<uint8_t> bytes;

    template <class T> void Put(const T& value)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        const auto* p = reinterpret_cast<const uint8_t*>(&value);
        bytes.insert(bytes.end(), p, p + sizeof(T));
    }
    // Numero de elementos + los elementos.
    template <class T> void PutArray(const std::vector<T>& v)
    {
        Put(uint32_t(v.size()));
        const auto* p = reinterpret_cast<const uint8_t*>(v.data());
        bytes.insert(bytes.end(), p, p + v.size() * sizeof(T));
    }
    void PutString(const std::string& s);
    bool SaveTo(const std::string& utf8Path) const;
};

// Lectura con comprobacion de limites: un archivo truncado o corrupto hace fallar la lectura
// (ok = false) en lugar de leer fuera del buffer.
struct BinaryReader
{
    static constexpr uint32_t MAX_COUNT = 256u * 1024 * 1024;   // tope de cordura para un archivo corrupto

    std::vector<uint8_t> bytes;
    size_t cursor = 0;
    bool ok = true;

    bool Load(const std::string& utf8Path) { ok = ReadWholeFile(utf8Path, bytes); return ok; }

    template <class T> T Get()
    {
        static_assert(std::is_trivially_copyable_v<T>);
        T value{};
        if (!ok || cursor + sizeof(T) > bytes.size()) { ok = false; return value; }
        std::memcpy(&value, bytes.data() + cursor, sizeof(T));
        cursor += sizeof(T);
        return value;
    }
    template <class T> void GetArray(std::vector<T>& v)
    {
        const uint32_t count = Get<uint32_t>();
        if (!ok || count > MAX_COUNT || cursor + size_t(count) * sizeof(T) > bytes.size()) { ok = false; return; }
        v.resize(count);
        std::memcpy(v.data(), bytes.data() + cursor, size_t(count) * sizeof(T));
        cursor += size_t(count) * sizeof(T);
    }
    std::string GetString();
    // true si la cabecera es la esperada.
    bool Header(uint32_t magic, uint32_t version) { return Get<uint32_t>() == magic && Get<uint32_t>() == version && ok; }
};
