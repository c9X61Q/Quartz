#pragma once
#include <array>

namespace Item {
// Preserve IDs used by existing Quartz saves. New atlas entries are after the skin.
enum Id {
    Air, Grass, Dirt, Stone, Cobble, Planks, Bricks, Sand, Log, GoldBlock, Bedrock,
    DiamondPick=29, DiamondShovel, DiamondSword, Bread, Apple,
    Table=113, Sandstone, Stick, Gold, Iron, Diamond, Wheat, Brick, Nugget,
    WoodPick, WoodShovel, WoodAxe, WoodSword, StonePick, StoneShovel, StoneAxe, StoneSword,
    IronPick, IronShovel, IronAxe, IronSword, GoldPick, GoldShovel, GoldAxe, GoldSword, DiamondAxe,
    Leather, IronHelmet, IronChest, IronLegs, IronBoots,
    DiamondHelmet, DiamondChest, DiamondLegs, DiamondBoots,
    CoarseDirt, Podzol, RedSand, Gravel, Ice, Snow, Mycelium, HardenedClay,
    WhiteClay, OrangeClay, YellowClay, SilverClay, BrownClay, RedClay, RedSandstone, Lily,
    Granite, Diorite, Andesite, CoalOre, IronOre, GoldOre, RedstoneOre, DiamondOre, LapisOre,
    Coal, Redstone, Lapis,
    TableTop, TableSide, SandstoneTop, SandstoneBottom, PodzolSide, MyceliumSide,
    RedSandstoneTop, RedSandstoneBottom, Water, Lava, FlowingLava,
    GrassTopUntinted, GrassSideUntinted, GrassSideOverlay,
    MossyCobble, Spawner, Chest, Saddle, Gunpowder, String, Bucket, GoldenApple, Record13, RecordCat,
    NameTag, GoldHorseArmor, IronHorseArmor, DiamondHorseArmor, EnchantedBook,
    Clay, SpruceLog, BirchLog, OakLeaves, SpruceLeaves, BirchLeaves, TallGrass, Fern,
    Dandelion, Poppy, BlueOrchid, Allium, AzureBluet, RedTulip, OrangeTulip, WhiteTulip, PinkTulip, OxeyeDaisy,
    Sunflower, Lilac, DoubleGrass, LargeFern, RoseBush, Peony, ClayBall, WheatSeeds,
    ChestSide, ChestTop, ChestBottom, SpruceLogTop, BirchLogTop,
    DoublePlantBottom, DoublePlantTop=DoublePlantBottom+6,
    SunflowerFront=DoublePlantTop+6, SunflowerBack, UpperPlant,
    OakLeavesWorld, TallGrassWorld, FernWorld,
    DeadBush=256, Cactus, Reeds, Pumpkin, Vine,
    PumpkinWest, PumpkinNorth, PumpkinEast, ReedsWorld, CactusTop, CactusBottom,
    PumpkinTop, PumpkinFace, VineWorld,
    VineState, VineLast=VineState+14,
    WaterFlowTile, Obsidian, SprucePlanks,SpruceStairs,OakFence,FlowerPot,Cauldron,
    CauldronTop,CauldronInner,CauldronBottom,BrownMushroom,
    LeatherHelmet,LeatherChest,LeatherLegs,LeatherBoots,
    ChainHelmet,ChainChest,ChainLegs,ChainBoots,
    GoldHelmet,GoldChest,GoldLegs,GoldBoots,
    SmoothSandstone,ChiseledSandstone,SandstoneSlab,SandstoneStairs,
    BlueClay,Tnt,StonePressurePlate,Emerald,Bone,RottenFlesh,TntTop,TntBottom,
    WaterBucket,LavaBucket,
    Furnace,FurnaceSide,FurnaceTop,FurnaceLitFront,Glass,Charcoal,BirchPlanks,CactusGreen,
    Pork,CookedPork,Beef,Steak,RawChicken,CookedChicken,Mutton,CookedMutton,RabbitMeat,CookedRabbit,Feather,RabbitHide,WhiteWool,
    Arrow,SpiderEye,Snowball,SnowLayerItem,PackedIce,Flint,FlintAndSteel,Bow,Egg,ExperienceBottle,
    Dispenser,DispenserFrontVertical,TripwireHook,Shears,TripwireTexture,
    Lever,Repeater,RedstoneTorch,RedstoneBlock,RepeaterOffTile,RepeaterOnTile,RepeaterSlabTile,UnlitRedstoneTorchTile,
    End, ArmorTileFirst=End, ArmorTileCount=10,
    AnimalTileFirst=ArmorTileFirst+ArmorTileCount, AnimalTileCount=21,
    FireTile=AnimalTileFirst+12,
    SkeletonBowTile=AnimalTileFirst+19,
    ArrowEntityTile=AnimalTileFirst+20,
    ParticleSheet=AnimalTileFirst+AnimalTileCount,
    RemoteSkinFirst=ParticleSheet+1, SlimeParticle=RemoteSkinFirst+73,
    DrinkablePotionParticle,SplashPotionParticle,RainWeatherTile,SnowWeatherTile,SnowyGrassSide,ExplosionParticle,
    RedstoneCross,RedstoneLine,RedstoneCrossOverlay,RedstoneLineOverlay,ExperienceOrbTile,
    FootprintParticle,BarrierParticle,GuardianElderTile,FireworkRocketTile,
    BowPull0,BowPull1,BowPull2,ItemGlintTile,TotalTiles,
    // Serialized as world edits. Reserve these block IDs independently of the atlas.
    WaterLevel1=1024, LavaLevel1=WaterLevel1+15, LavaLevel15=LavaLevel1+14,
    SpruceStairsWest=1072,SpruceStairsSouth,SpruceStairsNorth,
    SandstoneStairsWest,SandstoneStairsSouth,SandstoneStairsNorth,
    FurnaceWest=1080,FurnaceSouth,FurnaceEast,
    LitFurnaceNorth,LitFurnaceWest,LitFurnaceSouth,LitFurnaceEast,
    SnowLayer1=1088,SnowLayer8=SnowLayer1+7,
    PressedStonePlate=1104, RedstoneWire0, RedstoneWire15=RedstoneWire0+15,
    DispenserState0=1121, DispenserState13=DispenserState0+13,
    Tripwire0=1140,Tripwire15=Tripwire0+15,Hook0=1160,Hook15=Hook0+15,
    Lever0=1180,Lever15=Lever0+15,Repeater0=1200,Repeater31=Repeater0+31,
    RedstoneTorch0=1240,RedstoneTorch9=RedstoneTorch0+9
};
static_assert(UpperPlant==250); // Written to existing world files.
inline constexpr int atlasBankSize=256, heldLayer=65536; // Keep scene shaders in sync.
static_assert(TotalTiles>atlasBankSize && TotalTiles<=atlasBankSize*2 && TotalTiles<heldLayer);
static_assert(ItemGlintTile>=atlasBankSize); // scene.frag samples glint in extraTiles.
enum Tool {None, Pick, Shovel, Axe, Sword};
struct Nutrition {int food;float saturation;};
inline constexpr Nutrition nutrition(int id) {
    switch(id) {
    case Bread:return {5,.6f};
    case Apple:return {4,.3f};
    case Pork:return {3,0.3f};
    case CookedPork:return {8,0.8f};
    case Beef:return {3,0.3f};
    case Steak:return {8,0.8f};
    case RawChicken:return {2,0.3f};
    case CookedChicken:return {6,0.6f};
    case Mutton:return {2,0.3f};
    case CookedMutton:return {6,0.8f};
    case RabbitMeat:return {3,0.3f};
    case CookedRabbit:return {5,0.6f};
    case RottenFlesh:return {4,0.1f};
    case SpiderEye:return {2,.8f};
    default:return {};
    }
}
struct Definition {
    int id, vanilla;
    const char *model, *texture, *label;
    bool block=false;
    int durability=0;
    Tool tool=None;
    int tier=0;
    float speed=1;
    int armor=-1; // helmet, chestplate, leggings, boots
};
inline constexpr Definition catalog[]={
    {Grass,2,"grass","blocks/grass_top","tile.grass.name",true},
    {Dirt,3,"dirt","blocks/dirt","tile.dirt.default.name",true},
    {Stone,1,"stone","blocks/stone","tile.stone.stone.name",true},
    {Cobble,4,"cobblestone","blocks/cobblestone","tile.stonebrick.name",true},
    {Planks,5,"oak_planks","blocks/planks_oak","tile.wood.oak.name",true},
    {Bricks,45,"brick_block","blocks/brick","tile.brick.name",true},
    {Sand,12,"sand","blocks/sand","tile.sand.default.name",true},
    {Log,17,"oak_log","blocks/log_oak","tile.log.oak.name",true},
    {GoldBlock,41,"gold_block","blocks/gold_block","tile.blockGold.name",true},
    {Bedrock,7,"bedrock","blocks/bedrock","tile.bedrock.name",true},
    {Table,58,"crafting_table","blocks/crafting_table_front","tile.workbench.name",true},
    {Furnace,61,"furnace","blocks/furnace_front_off","tile.furnace.name",true},
    {Glass,20,"glass","blocks/glass","tile.glass.name",true},
    {Sandstone,24,"sandstone","blocks/sandstone_normal","tile.sandStone.default.name",true},
    {Stick,280,"stick","items/stick","item.stick.name"},
    {Gold,266,"gold_ingot","items/gold_ingot","item.ingotGold.name"},
    {Iron,265,"iron_ingot","items/iron_ingot","item.ingotIron.name"},
    {Diamond,264,"diamond","items/diamond","item.diamond.name"},
    {Wheat,296,"wheat","items/wheat","item.wheat.name"},
    {Brick,336,"brick","items/brick","item.brick.name"},
    {Nugget,371,"gold_nugget","items/gold_nugget","item.goldNugget.name"},
    {Bread,297,"bread","items/bread","item.bread.name"},
    {Apple,260,"apple","items/apple","item.apple.name"},
    {WoodPick,270,"wooden_pickaxe","items/wood_pickaxe","item.pickaxeWood.name",false,59,Pick,0,2},
    {WoodShovel,269,"wooden_shovel","items/wood_shovel","item.shovelWood.name",false,59,Shovel,0,2},
    {WoodAxe,271,"wooden_axe","items/wood_axe","item.hatchetWood.name",false,59,Axe,0,2},
    {WoodSword,268,"wooden_sword","items/wood_sword","item.swordWood.name",false,59,Sword,0,2},
    {StonePick,274,"stone_pickaxe","items/stone_pickaxe","item.pickaxeStone.name",false,131,Pick,1,4},
    {StoneShovel,273,"stone_shovel","items/stone_shovel","item.shovelStone.name",false,131,Shovel,1,4},
    {StoneAxe,275,"stone_axe","items/stone_axe","item.hatchetStone.name",false,131,Axe,1,4},
    {StoneSword,272,"stone_sword","items/stone_sword","item.swordStone.name",false,131,Sword,1,4},
    {IronPick,257,"iron_pickaxe","items/iron_pickaxe","item.pickaxeIron.name",false,250,Pick,2,6},
    {IronShovel,256,"iron_shovel","items/iron_shovel","item.shovelIron.name",false,250,Shovel,2,6},
    {IronAxe,258,"iron_axe","items/iron_axe","item.hatchetIron.name",false,250,Axe,2,6},
    {IronSword,267,"iron_sword","items/iron_sword","item.swordIron.name",false,250,Sword,2,6},
    {DiamondPick,278,"diamond_pickaxe","items/diamond_pickaxe","item.pickaxeDiamond.name",false,1561,Pick,3,8},
    {DiamondShovel,277,"diamond_shovel","items/diamond_shovel","item.shovelDiamond.name",false,1561,Shovel,3,8},
    {DiamondAxe,279,"diamond_axe","items/diamond_axe","item.hatchetDiamond.name",false,1561,Axe,3,8},
    {DiamondSword,276,"diamond_sword","items/diamond_sword","item.swordDiamond.name",false,1561,Sword,3,8},
    {GoldPick,285,"golden_pickaxe","items/gold_pickaxe","item.pickaxeGold.name",false,32,Pick,0,12},
    {GoldShovel,284,"golden_shovel","items/gold_shovel","item.shovelGold.name",false,32,Shovel,0,12},
    {GoldAxe,286,"golden_axe","items/gold_axe","item.hatchetGold.name",false,32,Axe,0,12},
    {GoldSword,283,"golden_sword","items/gold_sword","item.swordGold.name",false,32,Sword,0,12},
    {Leather,334,"leather","items/leather","item.leather.name"},
    {IronHelmet,306,"iron_helmet","items/iron_helmet","item.helmetIron.name",false,165,None,0,1,0},
    {IronChest,307,"iron_chestplate","items/iron_chestplate","item.chestplateIron.name",false,240,None,0,1,1},
    {IronLegs,308,"iron_leggings","items/iron_leggings","item.leggingsIron.name",false,225,None,0,1,2},
    {IronBoots,309,"iron_boots","items/iron_boots","item.bootsIron.name",false,195,None,0,1,3},
    {DiamondHelmet,310,"diamond_helmet","items/diamond_helmet","item.helmetDiamond.name",false,363,None,0,1,0},
    {DiamondChest,311,"diamond_chestplate","items/diamond_chestplate","item.chestplateDiamond.name",false,528,None,0,1,1},
    {DiamondLegs,312,"diamond_leggings","items/diamond_leggings","item.leggingsDiamond.name",false,495,None,0,1,2},
    {DiamondBoots,313,"diamond_boots","items/diamond_boots","item.bootsDiamond.name",false,429,None,0,1,3},
    {LeatherHelmet,298,"leather_helmet","items/leather_helmet","item.helmetCloth.name",false,55,None,0,1,0},
    {LeatherChest,299,"leather_chestplate","items/leather_chestplate","item.chestplateCloth.name",false,80,None,0,1,1},
    {LeatherLegs,300,"leather_leggings","items/leather_leggings","item.leggingsCloth.name",false,75,None,0,1,2},
    {LeatherBoots,301,"leather_boots","items/leather_boots","item.bootsCloth.name",false,65,None,0,1,3},
    {ChainHelmet,302,"chainmail_helmet","items/chainmail_helmet","item.helmetChain.name",false,165,None,0,1,0},
    {ChainChest,303,"chainmail_chestplate","items/chainmail_chestplate","item.chestplateChain.name",false,240,None,0,1,1},
    {ChainLegs,304,"chainmail_leggings","items/chainmail_leggings","item.leggingsChain.name",false,225,None,0,1,2},
    {ChainBoots,305,"chainmail_boots","items/chainmail_boots","item.bootsChain.name",false,195,None,0,1,3},
    {GoldHelmet,314,"golden_helmet","items/gold_helmet","item.helmetGold.name",false,77,None,0,1,0},
    {GoldChest,315,"golden_chestplate","items/gold_chestplate","item.chestplateGold.name",false,112,None,0,1,1},
    {GoldLegs,316,"golden_leggings","items/gold_leggings","item.leggingsGold.name",false,105,None,0,1,2},
    {GoldBoots,317,"golden_boots","items/gold_boots","item.bootsGold.name",false,91,None,0,1,3},
    {CoarseDirt,3,"coarse_dirt","blocks/dirt","tile.dirt.coarse.name",true},
    {Podzol,3,"podzol","blocks/dirt_podzol_top","tile.dirt.podzol.name",true},
    {RedSand,12,"red_sand","blocks/red_sand","tile.sand.red.name",true},
    {Gravel,13,"gravel","blocks/gravel","tile.gravel.name",true},
    {Ice,79,"ice","blocks/ice","tile.ice.name",true},
    {Snow,80,"snow","blocks/snow","tile.snow.name",true},
    {Mycelium,110,"mycelium","blocks/mycelium_top","tile.mycel.name",true},
    {HardenedClay,172,"hardened_clay","blocks/hardened_clay","tile.clayHardened.name",true},
    {WhiteClay,159,"white_stained_hardened_clay","blocks/hardened_clay_stained_white","tile.clayHardenedStained.white.name",true},
    {OrangeClay,159,"orange_stained_hardened_clay","blocks/hardened_clay_stained_orange","tile.clayHardenedStained.orange.name",true},
    {YellowClay,159,"yellow_stained_hardened_clay","blocks/hardened_clay_stained_yellow","tile.clayHardenedStained.yellow.name",true},
    {SilverClay,159,"silver_stained_hardened_clay","blocks/hardened_clay_stained_silver","tile.clayHardenedStained.silver.name",true},
    {BrownClay,159,"brown_stained_hardened_clay","blocks/hardened_clay_stained_brown","tile.clayHardenedStained.brown.name",true},
    {RedClay,159,"red_stained_hardened_clay","blocks/hardened_clay_stained_red","tile.clayHardenedStained.red.name",true},
    {RedSandstone,179,"red_sandstone","blocks/red_sandstone_normal","tile.redSandStone.default.name",true},
    {Lily,111,"waterlily","blocks/waterlily","tile.waterlily.name"},
    {Granite,1,"granite","blocks/stone_granite","tile.stone.granite.name",true},
    {Diorite,1,"diorite","blocks/stone_diorite","tile.stone.diorite.name",true},
    {Andesite,1,"andesite","blocks/stone_andesite","tile.stone.andesite.name",true},
    {CoalOre,16,"coal_ore","blocks/coal_ore","tile.oreCoal.name",true},
    {IronOre,15,"iron_ore","blocks/iron_ore","tile.oreIron.name",true},
    {GoldOre,14,"gold_ore","blocks/gold_ore","tile.oreGold.name",true},
    {RedstoneOre,73,"redstone_ore","blocks/redstone_ore","tile.oreRedstone.name",true},
    {DiamondOre,56,"diamond_ore","blocks/diamond_ore","tile.oreDiamond.name",true},
    {LapisOre,21,"lapis_ore","blocks/lapis_ore","tile.oreLapis.name",true},
    {Coal,263,"coal","items/coal","item.coal.name"},
    {Charcoal,263,"charcoal","items/charcoal","item.charcoal.name"},
    {Pork,319,"porkchop","items/porkchop_raw","item.porkchopRaw.name"},
    {CookedPork,320,"cooked_porkchop","items/porkchop_cooked","item.porkchopCooked.name"},
    {Beef,363,"beef","items/beef_raw","item.beefRaw.name"},
    {Steak,364,"cooked_beef","items/beef_cooked","item.beefCooked.name"},
    {RawChicken,365,"chicken","items/chicken_raw","item.chickenRaw.name"},
    {CookedChicken,366,"cooked_chicken","items/chicken_cooked","item.chickenCooked.name"},
    {Mutton,423,"mutton","items/mutton_raw","item.muttonRaw.name"},
    {CookedMutton,424,"cooked_mutton","items/mutton_cooked","item.muttonCooked.name"},
    {RabbitMeat,411,"rabbit","items/rabbit_raw","item.rabbitRaw.name"},
    {CookedRabbit,412,"cooked_rabbit","items/rabbit_cooked","item.rabbitCooked.name"},
    {Feather,288,"feather","items/feather","item.feather.name"},
    {RabbitHide,415,"rabbit_hide","items/rabbit_hide","item.rabbitHide.name"},
    {WhiteWool,35,"white_wool","blocks/wool_colored_white","tile.cloth.white.name",true},
    {CactusGreen,351,"dye_green","items/dye_powder_green","item.dyePowder.green.name"},
    {Redstone,331,"redstone","items/redstone_dust","item.redstone.name"},
    {Lapis,351,"dye_blue","items/dye_powder_blue","item.dyePowder.blue.name"},
    {MossyCobble,48,"mossy_cobblestone","blocks/cobblestone_mossy","tile.stoneMoss.name",true},
    {Spawner,52,"mob_spawner","blocks/mob_spawner","tile.mobSpawner.name",true},
    {Chest,54,"chest","entity/chest/normal","tile.chest.name",true},
    {Saddle,329,"saddle","items/saddle","item.saddle.name"},
    {Gunpowder,289,"gunpowder","items/gunpowder","item.sulphur.name"},
    {String,287,"string","items/string","item.string.name"},
    {Bucket,325,"bucket","items/bucket_empty","item.bucket.name"},
    {WaterBucket,326,"water_bucket","items/bucket_water","item.bucketWater.name"},
    {LavaBucket,327,"lava_bucket","items/bucket_lava","item.bucketLava.name"},
    {GoldenApple,322,"golden_apple","items/apple_golden","item.appleGold.name"},
    {Record13,2256,"record_13","items/record_13","item.record.name"},
    {RecordCat,2257,"record_cat","items/record_cat","item.record.name"},
    {NameTag,421,"name_tag","items/name_tag","item.nameTag.name"},
    {GoldHorseArmor,418,"golden_horse_armor","items/gold_horse_armor","item.horsearmorgold.name"},
    {IronHorseArmor,417,"iron_horse_armor","items/iron_horse_armor","item.horsearmormetal.name"},
    {DiamondHorseArmor,419,"diamond_horse_armor","items/diamond_horse_armor","item.horsearmordiamond.name"},
    {EnchantedBook,403,"enchanted_book","items/book_enchanted","item.enchantedBook.name"},
    {Clay,82,"clay","blocks/clay","tile.clay.name",true},
    {SpruceLog,17,"spruce_log","blocks/log_spruce","tile.log.spruce.name",true},
    {BirchLog,17,"birch_log","blocks/log_birch","tile.log.birch.name",true},
    {OakLeaves,18,"oak_leaves","blocks/leaves_oak","tile.leaves.oak.name",true},
    {SpruceLeaves,18,"spruce_leaves","blocks/leaves_spruce","tile.leaves.spruce.name",true},
    {BirchLeaves,18,"birch_leaves","blocks/leaves_birch","tile.leaves.birch.name",true},
    {TallGrass,31,"tall_grass","blocks/tallgrass","tile.tallgrass.grass.name",true},
    {Fern,31,"fern","blocks/fern","tile.tallgrass.fern.name",true},
    {Dandelion,37,"dandelion","blocks/flower_dandelion","tile.flower1.dandelion.name",true},
    {Poppy,38,"poppy","blocks/flower_rose","tile.flower2.poppy.name",true},
    {BlueOrchid,38,"blue_orchid","blocks/flower_blue_orchid","tile.flower2.blueOrchid.name",true},
    {Allium,38,"allium","blocks/flower_allium","tile.flower2.allium.name",true},
    {AzureBluet,38,"houstonia","blocks/flower_houstonia","tile.flower2.houstonia.name",true},
    {RedTulip,38,"red_tulip","blocks/flower_tulip_red","tile.flower2.tulipRed.name",true},
    {OrangeTulip,38,"orange_tulip","blocks/flower_tulip_orange","tile.flower2.tulipOrange.name",true},
    {WhiteTulip,38,"white_tulip","blocks/flower_tulip_white","tile.flower2.tulipWhite.name",true},
    {PinkTulip,38,"pink_tulip","blocks/flower_tulip_pink","tile.flower2.tulipPink.name",true},
    {OxeyeDaisy,38,"oxeye_daisy","blocks/flower_oxeye_daisy","tile.flower2.oxeyeDaisy.name",true},
    {Sunflower,175,"sunflower","blocks/double_plant_sunflower_front","tile.doublePlant.sunflower.name",true},
    {Lilac,175,"syringa","blocks/double_plant_syringa_top","tile.doublePlant.syringa.name",true},
    {DoubleGrass,175,"double_grass","blocks/double_plant_grass_top","tile.doublePlant.grass.name",true},
    {LargeFern,175,"double_fern","blocks/double_plant_fern_top","tile.doublePlant.fern.name",true},
    {RoseBush,175,"double_rose","blocks/double_plant_rose_top","tile.doublePlant.rose.name",true},
    {Peony,175,"paeonia","blocks/double_plant_paeonia_top","tile.doublePlant.paeonia.name",true},
    {ClayBall,337,"clay_ball","items/clay_ball","item.clay.name"},
    {WheatSeeds,295,"wheat_seeds","items/seeds_wheat","item.seeds.name"},
    {DeadBush,32,"dead_bush","blocks/deadbush","tile.deadbush.name",true},
    {Cactus,81,"cactus","blocks/cactus_side","tile.cactus.name",true},
    {Reeds,338,"reeds","items/reeds","item.reeds.name",true},
    {Pumpkin,86,"pumpkin","blocks/pumpkin_side","tile.pumpkin.name",true},
    {Vine,106,"vine","blocks/vine","tile.vine.name",true},
    {Obsidian,49,"obsidian","blocks/obsidian","tile.obsidian.name",true},
    {SprucePlanks,5,"spruce_planks","blocks/planks_spruce","tile.wood.spruce.name",true},
    {BirchPlanks,5,"birch_planks","blocks/planks_birch","tile.wood.birch.name",true},
    {SpruceStairs,134,"spruce_stairs","blocks/planks_spruce","tile.stairsWoodSpruce.name",true},
    {OakFence,85,"oak_fence","blocks/planks_oak","tile.fence.name",true},
    {FlowerPot,140,"flower_pot","blocks/flower_pot","item.flowerPot.name",true},
    {Cauldron,118,"cauldron","blocks/cauldron_side","item.cauldron.name",true},
    {SmoothSandstone,24,"smooth_sandstone","blocks/sandstone_smooth","tile.sandStone.smooth.name",true},
    {ChiseledSandstone,24,"chiseled_sandstone","blocks/sandstone_carved","tile.sandStone.chiseled.name",true},
    {SandstoneSlab,44,"sandstone_slab","blocks/sandstone_normal","tile.stoneSlab.sand.name",true},
    {SandstoneStairs,128,"sandstone_stairs","blocks/sandstone_normal","tile.stairsSandStone.name",true},
    {BlueClay,159,"blue_stained_hardened_clay","blocks/hardened_clay_stained_blue","tile.clayHardenedStained.blue.name",true},
    {Tnt,46,"tnt","blocks/tnt_side","tile.tnt.name",true},
    {StonePressurePlate,70,"stone_pressure_plate","blocks/stone","tile.pressurePlateStone.name",true},
    {Emerald,388,"emerald","items/emerald","item.emerald.name"},
    {Bone,352,"bone","items/bone","item.bone.name"},
    {RottenFlesh,367,"rotten_flesh","items/rotten_flesh","item.rottenFlesh.name"},
    {Arrow,262,"arrow","items/arrow","item.arrow.name"},
    {SpiderEye,375,"spider_eye","items/spider_eye","item.spiderEye.name"},
    {Snowball,332,"snowball","items/snowball","item.snowball.name"},
    {Egg,344,"egg","items/egg","item.egg.name"},
    {SnowLayerItem,78,"snow_layer","blocks/snow","tile.snow.name",true},
    {PackedIce,174,"packed_ice","blocks/ice_packed","tile.icePacked.name",true},
    {Flint,318,"flint","items/flint","item.flint.name"},
    {FlintAndSteel,259,"flint_and_steel","items/flint_and_steel","item.flintAndSteel.name",false,64},
    {Dispenser,23,"dispenser","blocks/dispenser_front_horizontal","tile.dispenser.name",true},
    {TripwireHook,131,"tripwire_hook","blocks/trip_wire_source","tile.tripWireSource.name",true},
    {Shears,359,"shears","items/shears","item.shears.name",false,238},
    {Lever,69,"lever","blocks/lever","tile.lever.name",true},
    {Repeater,356,"repeater","items/repeater","item.diode.name"},
    {RedstoneTorch,76,"redstone_torch","blocks/redstone_torch_on","tile.notGate.name",true},
    {RedstoneBlock,152,"redstone_block","blocks/redstone_block","tile.blockRedstone.name",true},
    {Bow,261,"bow","items/bow_standby","item.bow.name",false,384},
    {ExperienceBottle,384,"experience_bottle","items/experience_bottle","item.expBottle.name"}
};
inline constexpr auto byId=[] {
    std::array<Definition,End> result{};
    for(auto def:catalog) result[def.id]=def;
    return result;
}();
inline constexpr const Definition& get(int id) {return byId[id>0 && id<End?id:0];}
inline constexpr int limit(int id) {
    switch(id) {
    case Saddle:case Record13:case RecordCat:case GoldHorseArmor:case IronHorseArmor:
    case DiamondHorseArmor:case EnchantedBook:return 1;
    case Bucket:case Snowball:case Egg:return 16;
    case WaterBucket:case LavaBucket:return 1;
    default:return !get(id).id?0:get(id).durability?1:64;
    }
}
inline constexpr int dungeonItem(int vanilla) {
    for(const auto &def:catalog) if(def.vanilla==vanilla) return def.id;
    return Air;
}
inline constexpr bool pumpkin(int id) {return id==Pumpkin || (id>=PumpkinWest && id<=PumpkinEast);}
inline constexpr int pumpkinMeta(int id) {return id==Pumpkin?0:id-PumpkinWest+1;}
inline constexpr int fromPumpkinMeta(int meta) {return meta==0?int(Pumpkin):PumpkinWest+meta-1;}
inline constexpr bool vine(int id) {return id==Vine || (id>=VineState && id<=VineLast);}
inline constexpr int vineMeta(int id) {return id==Vine?0:id-VineState+1;}
inline constexpr int fromVineMeta(int meta) {return meta?VineState+meta-1:int(Vine);}
inline constexpr bool spruceStairs(int id) {return id==SpruceStairs || (id>=SpruceStairsWest && id<=SpruceStairsNorth);}
inline constexpr int spruceStairsMeta(int id) {return id==SpruceStairs?0:id-SpruceStairsWest+1;}
inline constexpr int fromSpruceStairsMeta(int meta) {return meta==0?int(SpruceStairs):SpruceStairsWest+meta-1;}
inline constexpr bool sandstoneStairs(int id) {return id==SandstoneStairs || (id>=SandstoneStairsWest && id<=SandstoneStairsNorth);}
inline constexpr bool stairs(int id) {return spruceStairs(id) || sandstoneStairs(id);}
inline constexpr int stairsMeta(int id) {
    if(spruceStairs(id)) return spruceStairsMeta(id);
    return id==SandstoneStairs?0:id-SandstoneStairsWest+1;
}
inline constexpr int fromSandstoneStairsMeta(int meta) {return meta?SandstoneStairsWest+meta-1:int(SandstoneStairs);}
inline constexpr bool furnace(int id) {return id==Furnace || (id>=FurnaceWest && id<=LitFurnaceEast);}
inline constexpr bool litFurnace(int id) {return id>=LitFurnaceNorth && id<=LitFurnaceEast;}
inline constexpr int furnaceFacing(int id) {
    return id==Furnace?0:litFurnace(id)?id-LitFurnaceNorth:id-FurnaceWest+1;
}
inline constexpr int furnaceState(int facing,bool lit) {
    return lit?LitFurnaceNorth+facing:facing?FurnaceWest+facing-1:int(Furnace);
}
inline constexpr bool planks(int id) {return id==Planks || id==SprucePlanks || id==BirchPlanks;}
inline constexpr bool snowLayer(int id) {return id>=SnowLayer1 && id<=SnowLayer8;}
inline constexpr int snowLayers(int id) {return id-SnowLayer1+1;}
inline constexpr bool stonePlate(int id) {return id==StonePressurePlate || id==PressedStonePlate;}
inline constexpr bool redstoneWire(int id) {return id>=RedstoneWire0 && id<=RedstoneWire15;}
inline constexpr int wirePower(int id) {return redstoneWire(id)?id-RedstoneWire0:0;}
inline constexpr bool dispenser(int id) {
    return id==Dispenser || (id>=DispenserState0 && id<=DispenserState13 && ((id-DispenserState0)&7)<6);
}
inline constexpr int dispenserMeta(int id) {return id==Dispenser?2:id-DispenserState0;}
inline constexpr int dispenserState(int meta) {
    // cq.a wraps indexes 6 and 7 to down and up.
    return DispenserState0+(meta&8)+(meta&7)%6;
}
inline constexpr bool tripwire(int id) {return id>=Tripwire0 && id<=Tripwire15;}
inline constexpr bool tripwireHook(int id) {return id==TripwireHook || (id>=Hook0 && id<=Hook15);}
inline constexpr int tripwireMeta(int id) {return id-Tripwire0;}
inline constexpr int hookMeta(int id) {return id==TripwireHook?2:id-Hook0;}
inline constexpr bool lever(int id) {return id==Lever || (id>=Lever0 && id<=Lever15);}
inline constexpr int leverMeta(int id) {return id==Lever?4:id-Lever0;}
inline constexpr bool repeater(int id) {return id>=Repeater0 && id<=Repeater31;}
inline constexpr int repeaterMeta(int id) {return (id-Repeater0)&15;}
inline constexpr int repeaterState(int meta,bool power=false) {return Repeater0+(meta&15)+(power?16:0);}
inline constexpr bool poweredRepeater(int id) {return id>=Repeater0+16 && id<=Repeater31;}
inline constexpr bool redstoneTorch(int id) {return id==RedstoneTorch || (id>=RedstoneTorch0 && id<=RedstoneTorch9);}
inline constexpr bool litRedstoneTorch(int id) {return id==RedstoneTorch || (id>=RedstoneTorch0+5 && id<=RedstoneTorch9);}
inline constexpr int torchMeta(int id) {return id==RedstoneTorch?5:(id-RedstoneTorch0)%5+1;}
inline constexpr int torchState(int meta,bool lit) {return RedstoneTorch0+(meta>=1 && meta<=4?meta-1:4)+(lit?5:0);}
inline constexpr std::array<int,3> leverDirection(int mount) {
    constexpr std::array<int,3> directions[]={{0,-1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1},{0,1,0},{0,1,0},{0,-1,0}};
    return directions[mount&7];
}
// cq.b indexes the horizontal facings as south, west, north, east.
inline constexpr std::array<std::array<int,3>,4> horizontalFacing{{{0,0,1},{-1,0,0},{0,0,-1},{1,0,0}}};
inline constexpr bool meltsInBlockLight(int id) {return id==Ice || id==Snow || snowLayer(id);}
inline constexpr int asItem(int id) {
    if(stonePlate(id)) return StonePressurePlate;
    if(redstoneWire(id)) return Redstone;
    if(dispenser(id)) return Dispenser;
    if(tripwire(id)) return String;
    if(tripwireHook(id)) return TripwireHook;
    if(lever(id)) return Lever;
    if(repeater(id)) return Repeater;
    if(redstoneTorch(id)) return RedstoneTorch;
    return furnace(id)?int(Furnace):pumpkin(id)?int(Pumpkin):vine(id)?int(Vine):
           spruceStairs(id)?int(SpruceStairs):sandstoneStairs(id)?int(SandstoneStairs):snowLayer(id)?int(SnowLayerItem):id;
}
inline constexpr bool water(int id) {return id==Water || (id>=WaterLevel1 && id<LavaLevel1);}
inline constexpr bool lava(int id) {return id==Lava || id==FlowingLava || (id>=LavaLevel1 && id<=LavaLevel15);}
inline constexpr bool liquid(int id) {return water(id) || lava(id);}
inline constexpr bool sameLiquid(int a,int b) {return water(a)?water(b):lava(a) && lava(b);}
inline constexpr int liquidLevel(int id) {return id>=WaterLevel1 && id<=LavaLevel15?(id-WaterLevel1)%15+1:0;}
inline constexpr bool liquidSource(int id) {return liquid(id) && liquidLevel(id)==0;}
inline constexpr int fromLiquidLevel(bool molten,int meta) {
    return meta?(molten?LavaLevel1:WaterLevel1)+meta-1:molten?Lava:Water;
}
inline constexpr float liquidSurface(int id) {
    int n=liquidLevel(id);
    return 1.f-((n>=8?0:n)+1)/9.f;
}
inline constexpr bool isBlock(int id) {
    return get(id).block || pumpkin(id) || vine(id) || liquid(id) || stairs(id) || furnace(id) || snowLayer(id) ||
           stonePlate(id) || redstoneWire(id) || dispenser(id) || tripwire(id) || tripwireHook(id) ||
           lever(id) || repeater(id) || redstoneTorch(id);
}
inline constexpr int tile(int id,int axis,int sign) {
    if(snowLayer(id)) return Snow;
    if(id==Grass && axis==1) return sign>0?11:Dirt;
    if(id==Log && axis==1) return 12;
    if(id==SpruceLog && axis==1) return SpruceLogTop;
    if(id==BirchLog && axis==1) return BirchLogTop;
    if(id==Table) return axis==1?(sign>0?TableTop:Planks):(axis==2 && sign<0?Table:TableSide);
    if(furnace(id)) {
        constexpr int frontAxis[]={2,0,2,0}, frontSign[]={-1,-1,1,1};
        int facing=furnaceFacing(id);
        return axis==1?FurnaceTop:axis==frontAxis[facing] && sign==frontSign[facing]?
               (litFurnace(id)?FurnaceLitFront:Furnace):FurnaceSide;
    }
    if(id==Sandstone || id==SandstoneSlab || sandstoneStairs(id))
        return axis!=1?Sandstone:sign>0?SandstoneTop:SandstoneBottom;
    if((id==SmoothSandstone || id==ChiseledSandstone) && axis==1) return SandstoneTop;
    if(dispenser(id)) {
        const int facing=dispenserMeta(id)&7;
        const int face=(axis==1?0:axis==2?2:4)+(sign>0);
        if(face==facing) return facing<2?DispenserFrontVertical:Dispenser;
        return axis==1 || facing<2?FurnaceTop:FurnaceSide;
    }
    if(id==Tnt && axis==1) return sign>0?TntTop:TntBottom;
    if(stonePlate(id)) return Stone;
    if(redstoneWire(id)) return RedstoneCross;
    if(id==RedSandstone && axis==1) return sign>0?RedSandstoneTop:RedSandstoneBottom;
    if(id==Podzol) return axis==1?(sign>0?Podzol:Dirt):PodzolSide;
    if(id==Mycelium) return axis==1?(sign>0?Mycelium:Dirt):MyceliumSide;
    if(id==Chest) return axis==1?(sign>0?ChestTop:ChestBottom):axis==2 && sign<0?Chest:ChestSide;
    if(id==Cactus && axis==1) return sign>0?CactusTop:CactusBottom;
    if(pumpkin(id)) {
        if(axis==1) return PumpkinTop;
        constexpr int faceAxis[]={2,0,2,0},faceSign[]={1,-1,-1,1};
        int facing=pumpkinMeta(id);
        return axis==faceAxis[facing] && sign==faceSign[facing]?PumpkinFace:Pumpkin;
    }
    if(liquid(id)) return water(id)?Water:Lava;
    return id;
}
inline constexpr bool translucent(int id) {return water(id) || id==Ice || id==Glass;}
inline constexpr bool log(int id) {return id==Log || id==SpruceLog || id==BirchLog;}
inline constexpr bool leaves(int id) {return id>=OakLeaves && id<=BirchLeaves;}
inline constexpr bool doublePlant(int id) {return id>=Sunflower && id<=Peony;}
inline constexpr bool plant(int id) {
    return (id>=TallGrass && id<=Peony) || id==UpperPlant || id==DeadBush || vine(id) || id==Reeds;
}
inline constexpr bool sprite(int id) {return !isBlock(id) || plant(id) || id==TripwireHook || id==Lever || id==RedstoneTorch;}
inline constexpr bool creativeRedstone(int id) {
    return id==Lever || id==Repeater || id==RedstoneTorch || id==RedstoneBlock || id==Redstone ||
           id==TripwireHook || id==Dispenser || id==StonePressurePlate || id==Tnt;
}
inline constexpr bool plantSoil(int id) {return id==Grass || id==Dirt || id==CoarseDirt || id==Podzol;}
inline constexpr bool replaceable(int id) {
    return !id || liquid(id) || id==SnowLayer1 || id==TallGrass || id==Fern || id==DoubleGrass || id==LargeFern || id==DeadBush;
}
inline constexpr bool solid(int id) {
    return id && !liquid(id) && id!=Lily && !stonePlate(id) && !redstoneWire(id) && !plant(id) && !snowLayer(id) &&
           !tripwire(id) && !tripwireHook(id) && !lever(id) && !repeater(id) && !redstoneTorch(id);
}
inline constexpr bool hasSolidCollision(int id) {return solid(id) || (snowLayer(id) && id!=SnowLayer1);}
inline constexpr bool occludes(int id) {
    return solid(id) && !translucent(id) && id!=Chest && id!=Spawner && id!=Cactus && !leaves(id) &&
           !stairs(id) && id!=SandstoneSlab && id!=OakFence && id!=FlowerPot && id!=Cauldron;
}
struct Bounds {
    std::array<double,3> lo,hi;
    bool operator==(const Bounds &) const=default;
};
inline constexpr Bounds bounds(int id) {
    if(repeater(id)) return {{0,0,0},{1,.125,1}};
    if(lever(id) || redstoneTorch(id)) {
        const bool torch=redstoneTorch(id);
        const auto facing=leverDirection(torch?torchMeta(id):leverMeta(id));
        if(facing[1]) {
            const double radius=torch?.1f:.25f;
            return {{.5-radius,facing[1]>0?0.:.4f,.5-radius},
                    {.5+radius,facing[1]>0?.6f:1.,.5+radius}};
        }
        const double radius=torch?.15f:3/16.;
        Bounds b{{.5-radius,.2f,.5-radius},{.5+radius,.8f,.5+radius}};
        const int axis=facing[0]?0:2;
        b.lo[axis]=facing[axis]>0?0.:1.f-2*radius;
        b.hi[axis]=facing[axis]>0?2*radius:1.;
        return b;
    }
    if(tripwire(id)) {
        const int meta=tripwireMeta(id);
        if(!(meta&2)) return {{0,0,0},{1,3/32.,1}};
        return meta&4?Bounds{{0,1/16.,0},{1,5/32.,1}}:Bounds{{0,0,0},{1,.5,1}};
    }
    if(tripwireHook(id)) {
        const auto facing=horizontalFacing[hookMeta(id)&3];
        Bounds b{{5/16.,.2f,5/16.},{11/16.,.8f,11/16.}};
        const int axis=facing[0]?0:2;
        b.lo[axis]=facing[axis]>0?0.:10/16.;
        b.hi[axis]=facing[axis]>0?6/16.:1.;
        return b;
    }
    if(id==SnowLayerItem) id=SnowLayer1;
    if(snowLayer(id)) return {{0,0,0},{1,snowLayers(id)/8.,1}};
    if(id==TallGrass || id==Fern || id==DeadBush) return {{.5f-.4f,0,.5f-.4f},{.5f+.4f,.8f,.5f+.4f}};
    if(id>=Dandelion && id<=OxeyeDaisy) return {{.5f-.2f,0,.5f-.2f},{.5f+.2f,.2f*3,.5f+.2f}};
    if(vine(id)) {
        int sides=vineMeta(id);
        if(sides==1) return {{0,0,15/16.},{1,1,1}};
        if(sides==2) return {{0,0,0},{1/16.,1,1}};
        if(sides==4) return {{0,0,0},{1,1,1/16.}};
        if(sides==8) return {{15/16.,0,0},{1,1,1}};
    }
    if(id==Reeds) return {{1/8.,0,1/8.},{7/8.,1,7/8.}};
    if(id==Cactus) return {{1/16.,0,1/16.},{15/16.,1,15/16.}};
    if(id==Chest) return {{1/16.,0,1/16.},{15/16.,14/16.,15/16.}};
    if(id==FlowerPot) return {{5/16.,0,5/16.},{11/16.,6/16.,11/16.}};
    if(id==OakFence) return {{6/16.,0,6/16.},{10/16.,1,10/16.}};
    if(id==SandstoneSlab) return {{0,0,0},{1,.5,1}};
    if(stonePlate(id)) return {{1/16.,0,1/16.},{15/16.,id==PressedStonePlate?1/32.:1/16.,15/16.}};
    if(redstoneWire(id)) return {{0,0,0},{1,1/16.,1}};
    return {{0,0,0},{1,id==Lily?1/64.:1,1}};
}
inline constexpr Bounds meshBounds(int id,int axis) {
    if(id==Cactus) {
        Bounds result={{0,0,0},{1,1,1}};
        if(axis!=1) {result.lo[axis]=1/16.;result.hi[axis]=15/16.;}
        return result;
    }
    return bounds(id);
}
inline constexpr bool ore(int id) {return id>=CoalOre && id<=LapisOre;}
inline constexpr bool rockVariant(int id) {return id>=Granite && id<=Andesite;}
inline constexpr bool sandstone(int id) {
    return id==Sandstone || id==SmoothSandstone || id==ChiseledSandstone || id==SandstoneSlab || sandstoneStairs(id);
}
inline constexpr bool pickRequired(int id) {
    return id==Stone || id==Cobble || id==MossyCobble || id==Spawner || id==Bricks || id==GoldBlock || id==RedstoneBlock || sandstone(id) ||
           id==RedSandstone || id==BlueClay || stonePlate(id) ||
           id==HardenedClay || id==Obsidian || furnace(id) || dispenser(id) || (id>=WhiteClay && id<=RedClay) || rockVariant(id) || ore(id);
}
inline constexpr int harvestTier(int id) {
    if(id==Obsidian) return 3;
    if(id==GoldBlock || id==GoldOre || id==DiamondOre || id==RedstoneOre) return 2;
    return id==IronOre || id==LapisOre ? 1:0;
}
inline constexpr bool canHarvest(int block,int item) {
    if(snowLayer(block) || block==Snow) return get(item).tool==Shovel;
    return !pickRequired(block) || (get(item).tool==Pick && get(item).tier>=harvestTier(block));
}
}
