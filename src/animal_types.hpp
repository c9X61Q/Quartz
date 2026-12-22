#pragma once
#include <cstdint>
#include <span>

namespace worldgen {
enum class AnimalKind : std::uint8_t {
    Skeleton=51,Spider=52,Zombie=54,CaveSpider=59,Witch=66,
    Pig=90,Sheep=91,Cow=92,Chicken=93,Wolf=95,Mooshroom=96,Horse=100,Rabbit=101
};

struct AnimalSpawnEntry { AnimalKind kind; int weight,min,max; };
std::span<const AnimalSpawnEntry> animalTable(int biome);
int animalTableOwner(int biome);
std::span<const AnimalSpawnEntry> monsterTable(int biome);
int monsterTableOwner(int biome);

struct AnimalSpawn {
    AnimalKind kind;
    int x,y,z; // Cell coordinates; horizontal spawn position is centered.
    float yaw;
    bool operator==(const AnimalSpawn &) const=default;
};

}
