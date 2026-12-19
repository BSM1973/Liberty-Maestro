#pragma once
#include <array>
#include <cstdint>
#include <vector>
namespace maestro {
struct Note { int tick, duration, pitch, velocity; };
struct Meter { int tick, numerator, denominator; };
struct Piece { int ppq=480; std::vector<Note> notes; std::vector<Meter> meters{{0,4,4}}; };
enum class Style { Cinematic, Chamber, Epic, Hybrid };
struct Settings { Style style=Style::Cinematic; int intensity=65,density=60,variation=35; };
struct Role { const char* french; const char* english; int channel,program; };
inline constexpr std::array<Role,7> roles{{
    {"Cordes","Strings",1,48},{"Cuivres","Brass",2,61},{"Bois","Woodwinds",3,73},
    {"Chœurs","Choir",4,52},{"Basses","Basses",5,43},{"Percussions","Percussion",10,0},{"Hybride","Hybrid",6,81}
}};
using Arrangement=std::array<std::vector<Note>,roles.size()>;
bool valid(const Piece&) noexcept;
int endTick(const Piece&) noexcept;
std::vector<int> barGrid(const Piece&);
Arrangement generate(const Piece&, Settings);
Piece demo();
} // namespace maestro
