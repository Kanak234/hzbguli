// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGCityDataSubsystem.h"
#include "HazaribaghGaliz.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMemory.h"

void UHGCityDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadCityJson();
}

void UHGCityDataSubsystem::LoadCityJson()
{
	if (bDataLoaded)
	{
		return;
	}

	TArray<FString> Candidates;
	Candidates.Add(FPaths::ProjectContentDir() / TEXT("Data/hazaribagh_osm.json"));
	Candidates.Add(FPaths::ProjectDir() / TEXT("Data/hazaribagh_osm.json"));

	FString JsonText;
	FString LoadedPath;
	for (const FString& Path : Candidates)
	{
		if (FFileHelper::LoadFileToString(JsonText, *Path))
		{
			LoadedPath = Path;
			break;
		}
	}

	if (JsonText.IsEmpty())
	{
		UE_LOG(LogHG, Error, TEXT("Failed to locate hazaribagh_osm.json in Content/Data or Data!"));
		return;
	}

	const double LoadStartSec = FPlatformTime::Seconds();
	const uint64 MemBeforeMB = FPlatformMemory::GetStats().UsedPhysical / (1024 * 1024);

	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogHG, Error, TEXT("Failed to parse %s"), *LoadedPath);
		return;
	}
	CachedOsmRoot = Root;
	JsonText.Empty(); // free raw 68 MB string immediately once DOM is built
	UE_LOG(LogHG, Log, TEXT("OSM JSON single-pass parse finished in %.2fs (RAM before=%lluMB, now=%lluMB)"),
		FPlatformTime::Seconds() - LoadStartSec, MemBeforeMB, FPlatformMemory::GetStats().UsedPhysical / (1024 * 1024));

	// Read Canary Hill center for analytical heightfield matching generated terrain mesh
	if (const TSharedPtr<FJsonObject>* MetaObj = nullptr; Root->TryGetObjectField(TEXT("meta"), MetaObj))
	{
		const TArray<TSharedPtr<FJsonValue>>* CanaryArr = nullptr;
		if ((*MetaObj)->TryGetArrayField(TEXT("canary_xy"), CanaryArr) && CanaryArr->Num() >= 2)
		{
			CanaryHillXY.X = (*CanaryArr)[0]->AsNumber();
			CanaryHillXY.Y = (*CanaryArr)[1]->AsNumber();
		}
	}

	// 1. Parse named Hazaribagh landmarks
	if (const TArray<TSharedPtr<FJsonValue>>* LmArr = nullptr; Root->TryGetArrayField(TEXT("landmarks"), LmArr))
	{
		for (const TSharedPtr<FJsonValue>& Val : *LmArr)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			if (!Obj.IsValid()) continue;
			FHGLandmark Lm;
			Lm.Name = Obj->GetStringField(TEXT("name"));
			Lm.Kind = Obj->GetStringField(TEXT("kind"));
			Lm.Description = Obj->GetStringField(TEXT("description"));
			Lm.Location.X = Obj->GetNumberField(TEXT("x"));
			Lm.Location.Y = Obj->GetNumberField(TEXT("y"));
			Lm.Location.Z = Obj->GetNumberField(TEXT("z"));
			Landmarks.Add(MoveTemp(Lm));
		}
	}

	// 2. Parse water polygons (Hazaribagh Jheel & ponds)
	if (const TArray<TSharedPtr<FJsonValue>>* WaterArr = nullptr; Root->TryGetArrayField(TEXT("water"), WaterArr))
	{
		for (const TSharedPtr<FJsonValue>& Val : *WaterArr)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			if (!Obj.IsValid()) continue;
			FHGWaterPolygon Poly;
			Poly.Name = Obj->GetStringField(TEXT("name"));
			const TArray<TSharedPtr<FJsonValue>>& Pts = Obj->GetArrayField(TEXT("polygon"));
			for (const TSharedPtr<FJsonValue>& PtVal : Pts)
			{
				const TArray<TSharedPtr<FJsonValue>>& XY = PtVal->AsArray();
				if (XY.Num() >= 2)
				{
					Poly.Points.Add(FVector2D(XY[0]->AsNumber(), XY[1]->AsNumber()));
				}
			}
			if (Poly.Points.Num() >= 3)
			{
				WaterPolygons.Add(MoveTemp(Poly));
			}
		}
	}

	// 2b. Parse OSM forests & rivers for minimap & district geography
	if (const TArray<TSharedPtr<FJsonValue>>* ForestsArr = nullptr; Root->TryGetArrayField(TEXT("forests"), ForestsArr))
	{
		for (const TSharedPtr<FJsonValue>& Val : *ForestsArr)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			if (!Obj.IsValid()) continue;
			FHGWaterPolygon Poly;
			Poly.Name = Obj->GetStringField(TEXT("name"));
			const TArray<TSharedPtr<FJsonValue>>& Pts = Obj->GetArrayField(TEXT("polygon"));
			for (const TSharedPtr<FJsonValue>& PtVal : Pts)
			{
				const TArray<TSharedPtr<FJsonValue>>& XY = PtVal->AsArray();
				if (XY.Num() >= 2) Poly.Points.Add(FVector2D(XY[0]->AsNumber(), XY[1]->AsNumber()));
			}
			if (Poly.Points.Num() >= 3) ForestPolygons.Add(MoveTemp(Poly));
		}
	}
	if (const TArray<TSharedPtr<FJsonValue>>* RiversArr = nullptr; Root->TryGetArrayField(TEXT("rivers"), RiversArr))
	{
		for (const TSharedPtr<FJsonValue>& Val : *RiversArr)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			if (!Obj.IsValid()) continue;
			const TArray<TSharedPtr<FJsonValue>>& Pts = Obj->GetArrayField(TEXT("points"));
			TArray<FVector2D> Poly2D;
			for (const TSharedPtr<FJsonValue>& PtVal : Pts)
			{
				const TArray<TSharedPtr<FJsonValue>>& XY = PtVal->AsArray();
				if (XY.Num() >= 2) Poly2D.Add(FVector2D(XY[0]->AsNumber(), XY[1]->AsNumber()));
			}
			if (Poly2D.Num() >= 2) MinimapRivers.Add(MoveTemp(Poly2D));
		}
	}

	// 3. Parse road polylines for fast culled vector minimap rendering
	if (const TArray<TSharedPtr<FJsonValue>>* RoadsArr = nullptr; Root->TryGetArrayField(TEXT("roads"), RoadsArr))
	{
		MinimapRoads.Reserve(RoadsArr->Num());
		MinimapRoadBounds.Reserve(RoadsArr->Num());
		for (const TSharedPtr<FJsonValue>& Val : *RoadsArr)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			if (!Obj.IsValid()) continue;
			const TArray<TSharedPtr<FJsonValue>>& Pts = Obj->GetArrayField(TEXT("points"));
			TArray<FVector2D> Poly2D;
			Poly2D.Reserve(Pts.Num());
			FBox2D Bounds(ForceInit);
			for (const TSharedPtr<FJsonValue>& PtVal : Pts)
			{
				const TArray<TSharedPtr<FJsonValue>>& XYZ = PtVal->AsArray();
				if (XYZ.Num() >= 2)
				{
					const FVector2D Pt(XYZ[0]->AsNumber(), XYZ[1]->AsNumber());
					Poly2D.Add(Pt);
					Bounds += Pt;
				}
			}
			if (Poly2D.Num() >= 2)
			{
				MinimapRoads.Add(MoveTemp(Poly2D));
				MinimapRoadBounds.Add(Bounds);
			}
		}
	}

	// 4. Parse road graph nodes
	if (const TArray<TSharedPtr<FJsonValue>>* NodesArr = nullptr; Root->TryGetArrayField(TEXT("graph_nodes"), NodesArr))
	{
		RoadNodes.Reserve(NodesArr->Num());
		for (const TSharedPtr<FJsonValue>& Val : *NodesArr)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			if (!Obj.IsValid()) continue;
			FHGRoadNode Node;
			Node.Id = static_cast<int64>(Obj->GetNumberField(TEXT("id")));
			Node.Location.X = Obj->GetNumberField(TEXT("x"));
			Node.Location.Y = Obj->GetNumberField(TEXT("y"));
			Node.Location.Z = Obj->GetNumberField(TEXT("z"));
			Node.bIsIntersection = Obj->GetBoolField(TEXT("is_intersection"));
			const int32 Idx = RoadNodes.Add(MoveTemp(Node));
			OsmIdToNodeIndex.Add(RoadNodes[Idx].Id, Idx);
		}
	}

	// 5. Parse directed edges and populate adjacency lists
	if (const TArray<TSharedPtr<FJsonValue>>* EdgesArr = nullptr; Root->TryGetArrayField(TEXT("graph_edges"), EdgesArr))
	{
		RoadEdges.Reserve(EdgesArr->Num());
		for (const TSharedPtr<FJsonValue>& Val : *EdgesArr)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			if (!Obj.IsValid()) continue;
			const int64 UId = static_cast<int64>(Obj->GetNumberField(TEXT("u")));
			const int64 VId = static_cast<int64>(Obj->GetNumberField(TEXT("v")));
			const int32* FromIdx = OsmIdToNodeIndex.Find(UId);
			const int32* ToIdx = OsmIdToNodeIndex.Find(VId);
			if (!FromIdx || !ToIdx) continue;

			FHGRoadEdge Edge;
			Edge.FromNodeIdx = *FromIdx;
			Edge.ToNodeIdx = *ToIdx;
			Edge.LengthCm = Obj->GetNumberField(TEXT("len"));
			Edge.WidthCm = Obj->GetNumberField(TEXT("width"));
			Edge.SpeedKmh = Obj->GetNumberField(TEXT("speed"));
			Edge.RoadClass = Obj->GetStringField(TEXT("class"));
			Edge.RoadName = Obj->GetStringField(TEXT("name"));

			const int32 EdgeIdx = RoadEdges.Add(MoveTemp(Edge));
			RoadNodes[*FromIdx].OutgoingEdgeIndices.Add(EdgeIdx);
		}
	}

	// Build 512m spatial grid index for O(1) nearest-node lookups across 193k+ district nodes
	constexpr double CellSizeCm = 51200.0;
	for (int32 i = 0; i < RoadNodes.Num(); ++i)
	{
		if (RoadNodes[i].OutgoingEdgeIndices.Num() == 0) continue;
		const int32 CX = FMath::FloorToInt(RoadNodes[i].Location.X / CellSizeCm);
		const int32 CY = FMath::FloorToInt(RoadNodes[i].Location.Y / CellSizeCm);
		RoadNodeGrid.FindOrAdd(FIntPoint(CX, CY)).Add(i);
	}

	bDataLoaded = true;
	UE_LOG(LogHG, Log, TEXT("CityData loaded from %s: %d nodes, %d edges, %d landmarks, %d water polygons."),
		*LoadedPath, RoadNodes.Num(), RoadEdges.Num(), Landmarks.Num(), WaterPolygons.Num());
}

void UHGCityDataSubsystem::ReleaseCachedOsmRoot()
{
	if (CachedOsmRoot.IsValid())
	{
		const uint64 BeforeMB = FPlatformMemory::GetStats().UsedPhysical / (1024 * 1024);
		CachedOsmRoot.Reset();
		UE_LOG(LogHG, Log, TEXT("Released shared OSM JSON DOM (RAM before=%lluMB, after=%lluMB)"),
			BeforeMB, FPlatformMemory::GetStats().UsedPhysical / (1024 * 1024));
	}
}

float UHGCityDataSubsystem::GetTerrainZAt(float XCm, float YCm) const
{
	// Flat voxel world ground plane sits uniformly at Z = 0.0 cm (1 block = 100 UU)
	return 0.0f;
}

FVector UHGCityDataSubsystem::GetLandmarkLocation(const FString& LandmarkName, bool& bOutFound) const
{
	for (const FHGLandmark& Lm : Landmarks)
	{
		if (Lm.Name.Equals(LandmarkName, ESearchCase::IgnoreCase))
		{
			bOutFound = true;
			return Lm.Location;
		}
	}
	bOutFound = false;
	return FVector::ZeroVector;
}

FString UHGCityDataSubsystem::GetNearestDistrictName(const FVector& WorldLocation) const
{
	float BestDistSq = TNumericLimits<float>::Max();
	FString BestName = TEXT("Hazaribagh City");
	for (const FHGLandmark& Lm : Landmarks)
	{
		const float DistSq = FVector::DistSquared2D(WorldLocation, Lm.Location);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestName = Lm.Name;
		}
	}
	return BestName;
}

int32 UHGCityDataSubsystem::FindNearestRoadNode(const FVector& WorldLocation) const
{
	constexpr double CellSizeCm = 51200.0;
	const int32 CX = FMath::FloorToInt(WorldLocation.X / CellSizeCm);
	const int32 CY = FMath::FloorToInt(WorldLocation.Y / CellSizeCm);

	int32 BestIdx = INDEX_NONE;
	double BestDistSq = TNumericLimits<double>::Max();

	for (int32 Ring = 1; Ring <= 6 && BestIdx == INDEX_NONE; Ring += 2)
	{
		for (int32 dy = -Ring; dy <= Ring; ++dy)
		{
			for (int32 dx = -Ring; dx <= Ring; ++dx)
			{
				if (const TArray<int32>* Bucket = RoadNodeGrid.Find(FIntPoint(CX + dx, CY + dy)))
				{
					for (int32 Idx : *Bucket)
					{
						const double D = FVector::DistSquared2D(WorldLocation, RoadNodes[Idx].Location);
						if (D < BestDistSq)
						{
							BestDistSq = D;
							BestIdx = Idx;
						}
					}
				}
			}
		}
	}

	if (BestIdx != INDEX_NONE) return BestIdx;

	for (int32 i = 0; i < RoadNodes.Num(); ++i)
	{
		if (RoadNodes[i].OutgoingEdgeIndices.Num() == 0) continue;
		const double D = FVector::DistSquared2D(WorldLocation, RoadNodes[i].Location);
		if (D < BestDistSq)
		{
			BestDistSq = D;
			BestIdx = i;
		}
	}
	return BestIdx;
}

bool UHGCityDataSubsystem::FindRoadPathAStar(int32 StartNodeIdx, int32 GoalNodeIdx, TArray<int32>& OutNodePath) const
{
	OutNodePath.Reset();
	if (!RoadNodes.IsValidIndex(StartNodeIdx) || !RoadNodes.IsValidIndex(GoalNodeIdx))
	{
		return false;
	}
	if (StartNodeIdx == GoalNodeIdx)
	{
		OutNodePath.Add(StartNodeIdx);
		return true;
	}

	struct FOpenEntry
	{
		int32 NodeIdx;
		float FScore;
		bool operator<(const FOpenEntry& Other) const { return FScore < Other.FScore; }
	};

	TMap<int32, float> GScore;
	TMap<int32, int32> CameFrom;
	TSet<int32> Closed;
	GScore.Reserve(2048);
	CameFrom.Reserve(2048);
	Closed.Reserve(2048);

	const FVector GoalLoc = RoadNodes[GoalNodeIdx].Location;
	GScore.Add(StartNodeIdx, 0.0f);

	TArray<FOpenEntry> Heap;
	Heap.Reserve(2048);
	Heap.HeapPush({StartNodeIdx, static_cast<float>(FVector::Dist2D(RoadNodes[StartNodeIdx].Location, GoalLoc))});

	int32 Expansions = 0;
	constexpr int32 MaxExpansions = 6000;

	while (Heap.Num() > 0 && Expansions++ < MaxExpansions)
	{
		FOpenEntry Current;
		Heap.HeapPop(Current, EAllowShrinking::No);

		if (Current.NodeIdx == GoalNodeIdx)
		{
			int32 Trace = GoalNodeIdx;
			while (Trace != INDEX_NONE)
			{
				OutNodePath.Add(Trace);
				const int32* Prev = CameFrom.Find(Trace);
				Trace = Prev ? *Prev : INDEX_NONE;
			}
			Algo::Reverse(OutNodePath);
			return true;
		}

		if (Closed.Contains(Current.NodeIdx)) continue;
		Closed.Add(Current.NodeIdx);

		const float CurrentG = GScore.FindRef(Current.NodeIdx);
		for (int32 EdgeIdx : RoadNodes[Current.NodeIdx].OutgoingEdgeIndices)
		{
			const FHGRoadEdge& Edge = RoadEdges[EdgeIdx];
			const int32 Neighbor = Edge.ToNodeIdx;
			if (Closed.Contains(Neighbor)) continue;

			const float TentativeG = CurrentG + Edge.LengthCm;
			const float* ExistingG = GScore.Find(Neighbor);
			if (!ExistingG || TentativeG < *ExistingG)
			{
				CameFrom.Add(Neighbor, Current.NodeIdx);
				GScore.Add(Neighbor, TentativeG);
				const float H = static_cast<float>(FVector::Dist2D(RoadNodes[Neighbor].Location, GoalLoc));
				Heap.HeapPush({Neighbor, TentativeG + H});
			}
		}
	}

	return false;
}
