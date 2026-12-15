#include "BinaryFile.h"

#include <filesystem>
#include <fstream>

static std::filesystem::path FromUtf8(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }

bool ReadWholeFile(const std::string& utf8Path, std::vector<uint8_t>& out)
{
    // De una vez con el tamano del archivo (leerlo byte a byte con istreambuf_iterator era muy lento).
    std::ifstream file(FromUtf8(utf8Path), std::ios::binary | std::ios::ate);
    if (!file) return false;
    const std::streamsize size = file.tellg();
    if (size < 0) return false;
    out.resize(size_t(size));
    file.seekg(0);
    return bool(file.read(reinterpret_cast<char*>(out.data()), size));
}

void BinaryWriter::PutString(const std::string& s)
{
    Put(uint32_t(s.size()));
    bytes.insert(bytes.end(), s.begin(), s.end());
}

bool BinaryWriter::SaveTo(const std::string& utf8Path) const
{
    std::ofstream file(FromUtf8(utf8Path), std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    return bool(file);
}

std::string BinaryReader::GetString()
{
    std::vector<char> chars;
    GetArray(chars);
    return std::string(chars.begin(), chars.end());
}
