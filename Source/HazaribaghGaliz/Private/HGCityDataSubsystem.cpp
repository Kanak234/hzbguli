// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGCityDataSubsystem.h"
#include "HazaribaghGaliz.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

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

	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogHG, Error, TEXT("Failed to parse %s"), *LoadedPath);
		return;
	}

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

	// 3. Parse road polylines for fast vector minimap rendering
	if (const TArray<TSharedPtr<FJsonValue>>* RoadsArr = nullptr; Root->TryGetArrayField(TEXT("roads"), RoadsArr))
	{
		MinimapRoads.Reserve(RoadsArr->Num());
		for (const TSharedPtr<FJsonValue>& Val : *RoadsArr)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			if (!Obj.IsValid()) continue;
			const TArray<TSharedPtr<FJsonValue>>& Pts = Obj->GetArrayField(TEXT("points"));
			TArray<FVector2D> Poly2D;
			Poly2D.Reserve(Pts.Num());
			for (const TSharedPtr<FJsonValue>& PtVal : Pts)
			{
				const TArray<TSharedPtr<FJsonValue>>& XYZ = PtVal->AsArray();
				if (XYZ.Num() >= 2)
				{
					Poly2D.Add(FVector2D(XYZ[0]->AsNumber(), XYZ[1]->AsNumber()));
				}
			}
			if (Poly2D.Num() >= 2)
			{
				MinimapRoads.Add(MoveTemp(Poly2D));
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

	bDataLoaded = true;
	UE_LOG(LogHG, Log, TEXT("CityData loaded from %s: %d nodes, %d edges, %d landmarks, %d water polygons."),
		*LoadedPath, RoadNodes.Num(), RoadEdges.Num(), Landmarks.Num(), WaterPolygons.Num());
}

float UHGCityDataSubsystem::GetTerrainZAt(float XCm, float YCm) const
{
	// Matches Canary Hill Gaussian elevation from fetch_osm_hazaribagh.py
	const double DxM = (static_cast<double>(XCm) - CanaryHillXY.X) / 100.0;
	const double DyM = (static_cast<double>(YCm) - CanaryHillXY.Y) / 100.0;
	const double DistSq = DxM * DxM + DyM * DyM;
	const double Hill = 7800.0 * FMath::Exp(-DistSq / (2.0 * 240.0 * 240.0));
	return (Hill < 30.0) ? 0.0f : static_cast<float>(Hill);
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
	int32 BestIdx = INDEX_NONE;
	double BestDistSq = TNumericLimits<double>::Max();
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

	const int32 N = RoadNodes.Num();
	TArray<float> GScore;
	GScore.Init(TNumericLimits<float>::Max(), N);
	TArray<int32> CameFrom;
	CameFrom.Init(INDEX_NONE, N);
	TArray<uint8> Closed;
	Closed.Init(0, N);

	const FVector GoalLoc = RoadNodes[GoalNodeIdx].Location;
	GScore[StartNodeIdx] = 0.0f;

	TArray<FOpenEntry> Heap;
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
				Trace = CameFrom[Trace];
			}
			Algo::Reverse(OutNodePath);
			return true;
		}

		if (Closed[Current.NodeIdx]) continue;
		Closed[Current.NodeIdx] = 1;

		for (int32 EdgeIdx : RoadNodes[Current.NodeIdx].OutgoingEdgeIndices)
		{
			const FHGRoadEdge& Edge = RoadEdges[EdgeIdx];
			const int32 Neighbor = Edge.ToNodeIdx;
			if (Closed[Neighbor]) continue;

			const float TentativeG = GScore[Current.NodeIdx] + Edge.LengthCm;
			if (TentativeG < GScore[Neighbor])
			{
				CameFrom[Neighbor] = Current.NodeIdx;
				GScore[Neighbor] = TentativeG;
				const float H = static_cast<float>(FVector::Dist2D(RoadNodes[Neighbor].Location, GoalLoc));
				Heap.HeapPush({Neighbor, TentativeG + H});
			}
		}
	}

	return false;
}
