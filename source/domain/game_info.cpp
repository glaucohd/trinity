#include "domain/game_info.hpp"

#include "domain/language.hpp"
#include "domain/table_line.hpp"

namespace trinity {

std::optional<GameInfo> findGameInfo(std::string_view table, std::string_view code) {
    std::string_view line = tableLine(table, code);
    if (!line.data()) return std::nullopt;
    GameInfo info;
    for (std::string* field : {&info.year, &info.players, &info.genre, &info.developer}) {
        const std::string_view value = line.substr(0, line.find('|'));
        *field = value;
        line.remove_prefix(value.size() < line.size() ? value.size() + 1 : value.size());
    }
    return info;
}

std::string genreName(const std::string& genre) {
    constexpr const char* kNames[][2] = {
        {"Plataforma", "Platform"},
        {"Esportes", "Sports"},
        {"Corrida", "Racing"},
        {"Aventura", "Adventure"},
        {"Coletânea", "Compilation"},
        {"Ação", "Action"},
        {"Estratégia", "Strategy"},
        {"Tiro", "Shooter"},
        {"Quebra-cabeça", "Puzzle"},
        {"Simulação", "Simulation"},
        {"Luta", "Fighting"},
        {"Briga de rua", "Beat 'em up"},
        {"Tabuleiro", "Board game"},
        {"Cartas", "Cards"},
        {"Música", "Music"},
        {"Caça e pesca", "Hunting and fishing"},
        {"Variado", "Various"},
        {"Perguntas", "Quiz"},
        {"Cassino", "Casino"},
        {"Raciocínio", "Brain training"},
        {"Educativo", "Educational"},
    };
    for (const auto& name : kNames) {
        if (genre == name[0]) return say(name[1], name[0]);
    }
    return genre;  // "RPG", "Pinball" and "Casual" are the same in both
}

}  // namespace trinity
