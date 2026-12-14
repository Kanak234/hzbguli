// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HGVoxelTypes.generated.h"

/**
 * Enumerates every original 16x16 voxel block type in Hazaribagh Galiz.
 * Why: Drives per-block Hierarchical Instanced Static Mesh (HISM) batches in
 *      AHGCityLoader and matches generated /Game/City/Voxel/Materials/MV_* assets.
 */
UENUM(BlueprintType)
enum class EHGVoxelBlock : uint8
{
	Grass = 0,
	Dirt,
	Asphalt,
	RoadMarkWhite,
	RoadMarkYellow,
	FootpathStone,
	Brick,
	PlasterCream,
	PlasterPink,
	PlasterBlue,
	PlasterMint,
	PlasterYellow,
	PlasterWhite,
	Concrete,
	GlassWindow,
	WoodDoor,
	ShopShutter,
	RoofSlab,
	Water,
	TreeLog,
	Leaves,
	StreetlightLamp,
	AwningStriped,
	Signboard,
	Count UMETA(Hidden)
};

namespace HGVoxelInfo
{
	static constexpr int32 BlockCount = static_cast<int32>(EHGVoxelBlock::Count);
	static constexpr float BlockSizeUU = 100.0f; // 1 block = 1 meter = 100 Unreal Units
	static constexpr int32 ChunkSizeBlocks = 16; // 16x16 block streaming chunks

	inline const TCHAR* GetBlockAssetSuffix(EHGVoxelBlock Block)
	{
		switch (Block)
		{
		case EHGVoxelBlock::Grass:           return TEXT("Grass");
		case EHGVoxelBlock::Dirt:            return TEXT("Dirt");
		case EHGVoxelBlock::Asphalt:         return TEXT("Asphalt");
		case EHGVoxelBlock::RoadMarkWhite:   return TEXT("RoadMarkWhite");
		case EHGVoxelBlock::RoadMarkYellow:  return TEXT("RoadMarkYellow");
		case EHGVoxelBlock::FootpathStone:   return TEXT("FootpathStone");
		case EHGVoxelBlock::Brick:           return TEXT("Brick");
		case EHGVoxelBlock::PlasterCream:    return TEXT("PlasterCream");
		case EHGVoxelBlock::PlasterPink:     return TEXT("PlasterPink");
		case EHGVoxelBlock::PlasterBlue:     return TEXT("PlasterBlue");
		case EHGVoxelBlock::PlasterMint:     return TEXT("PlasterMint");
		case EHGVoxelBlock::PlasterYellow:   return TEXT("PlasterYellow");
		case EHGVoxelBlock::PlasterWhite:    return TEXT("PlasterWhite");
		case EHGVoxelBlock::Concrete:        return TEXT("Concrete");
		case EHGVoxelBlock::GlassWindow:     return TEXT("GlassWindow");
		case EHGVoxelBlock::WoodDoor:        return TEXT("WoodDoor");
		case EHGVoxelBlock::ShopShutter:     return TEXT("ShopShutter");
		case EHGVoxelBlock::RoofSlab:        return TEXT("RoofSlab");
		case EHGVoxelBlock::Water:           return TEXT("Water");
		case EHGVoxelBlock::TreeLog:         return TEXT("TreeLog");
		case EHGVoxelBlock::Leaves:          return TEXT("Leaves");
		case EHGVoxelBlock::StreetlightLamp: return TEXT("StreetlightLamp");
		case EHGVoxelBlock::AwningStriped:   return TEXT("AwningStriped");
		case EHGVoxelBlock::Signboard:       return TEXT("Signboard");
		default:                             return TEXT("Concrete");
		}
	}
}
