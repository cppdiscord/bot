#include "commands.h"
#include <format>
#include <filesystem>
#include <string>
#include <fstream>

std::string cmd::utils::readFileLine(const std::filesystem::path& path, int &index)
{
    std::ifstream file(path);

    std::string line;
    
    [[likely]] if (file.is_open())
    {
        for (int i = 0; std::getline(file, line) && i < index; i++);

        // validate next line
        if (std::string next; line.length() == 0 || !getline(file, next))
            index = 0;
        else
            index++;
    }
    else
        line = std::format("[!] Could not open {}", path.filename().string());
    
    return line;
}
