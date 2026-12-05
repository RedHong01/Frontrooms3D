#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsPoolGeometry.hpp"

namespace FrontRoomsPoolRoute
{
    struct FStandIn
    {
        FString Kit;
        FVector Position = FVector::ZeroVector; // Unity X, Y, Z metres relative to the room.
        float Yaw = 0.f;
        float Length = 0.f;
        bool bCollider = false;
        bool bFromBase = false;
    };

    struct FColumn
    {
        FIntPoint Corner = FIntPoint::ZeroValue;
        bool bLarge = false;
    };

    struct FRoom
    {
        int32 Index = INDEX_NONE;
        FString Id;
        FString Part;
        FIntPoint Origin = FIntPoint::ZeroValue;
        int32 Width = 0;
        int32 Depth = 0;
        frontrooms::migration::ZoneTheme Theme = frontrooms::migration::ZoneTheme::Level0;
        frontrooms::migration::pool::Ceiling Ceiling = frontrooms::migration::pool::Ceiling::Tile;
        frontrooms::migration::pool::LampKit LampKit = frontrooms::migration::pool::LampKit::None;
        frontrooms::migration::pool::Upper Upper = frontrooms::migration::pool::Upper::None;
        float BaseY = 0.f;
        float CeilingY = 0.f;
        float TileTop = 99.f;
        float BandLow = 0.f;
        float BandHigh = 0.f;
        bool bBandOnFloor = false;
        int32 ColumnMode = 0;
        TArray<FColumn> Columns;
        TArray<FStandIn> StandIns;
    };

    struct FCell
    {
        FIntPoint Coord = FIntPoint::ZeroValue;
        int32 Room = INDEX_NONE;
        frontrooms::migration::pool::CellTerrain Terrain;
        frontrooms::migration::ModuleLamp Lamp = frontrooms::migration::ModuleLamp::Auto;
    };

    struct FEdge
    {
        FIntPoint A = FIntPoint::ZeroValue;
        FIntPoint B = FIntPoint::ZeroValue;
        frontrooms::migration::EdgeKind Kind = frontrooms::migration::EdgeKind::Wall;
        frontrooms::migration::pool::EdgeStyle Style = frontrooms::migration::pool::EdgeStyle::None;
        float Width = 0.f;
        float Crown = 0.f;
        uint8 Trim = 0;
        FName Role;
    };

    struct FOutsideCell
    {
        FIntPoint Coord = FIntPoint::ZeroValue;
        frontrooms::migration::ZoneTheme Theme = frontrooms::migration::ZoneTheme::Level0;
        frontrooms::migration::ZoneHeight Height = frontrooms::migration::ZoneHeight::Standard;
        frontrooms::migration::ModuleLamp Lamp = frontrooms::migration::ModuleLamp::Auto;
        bool bReserved = false;
    };

    struct FOutsideEdge
    {
        FIntPoint A = FIntPoint::ZeroValue;
        FIntPoint B = FIntPoint::ZeroValue;
        frontrooms::migration::EdgeKind Kind = frontrooms::migration::EdgeKind::Wall;
        frontrooms::migration::EdgeKind CacheKind = frontrooms::migration::EdgeKind::Wall;
        float Height = 0.f;
        float OpeningWidth = 0.f;
        float OpeningCenter = 0.f;
        float OpeningTop = 0.f;
        float Sill = 0.f;
        FName Role;
    };

    struct FFloorProbe
    {
        FIntPoint Cell = FIntPoint::ZeroValue;
        float U = 0.f, V = 0.f;
        float FloorY = 0.f, StepY = 0.f;
    };

    struct FFocus
    {
        FString Name;
        FIntPoint Cell = FIntPoint::ZeroValue;
        FVector Position = FVector::ZeroVector; // Unity X, Y, Z metres in the plan.
        FVector Look = FVector::ZeroVector;
    };

    struct FLanding
    {
        FIntPoint Head = FIntPoint::ZeroValue;
        FIntPoint Foot = FIntPoint::ZeroValue;
        FIntPoint GateInside = FIntPoint::ZeroValue;
        FIntPoint GateOutside = FIntPoint::ZeroValue;
    };

    struct FExit
    {
        FIntRect Area;
        FIntPoint NextDoor = FIntPoint::ZeroValue;
        int32 Distance = 0;
    };

    struct FPlan
    {
        FString SourceCommit;
        FString UnityVersion;
        FString PlanHash;
        int32 Seed = 0;
        int32 Variant = 0;
        int32 Floor = 0;
        FIntPoint Origin = FIntPoint::ZeroValue;
        FIntPoint ArrivalCell = FIntPoint::ZeroValue;
        FIntPoint ArrivalDoor = FIntPoint::ZeroValue;
        FIntPoint EntranceOutside = FIntPoint::ZeroValue;
        FIntPoint EntranceIn = FIntPoint::ZeroValue;
        FIntPoint FrontCell = FIntPoint::ZeroValue;
        FIntPoint ExitCell = FIntPoint::ZeroValue;
        TArray<FRoom> Rooms;
        TArray<FCell> Cells;
        TArray<FEdge> Edges;
        TArray<FOutsideCell> OutsideCells;
        TArray<FOutsideEdge> OutsideEdges;
        TArray<FFloorProbe> FloorProbes;
        TArray<FFocus> Focus;
        TArray<FIntPoint> Route;
        TArray<FIntPoint> ReturnRoute;
        TArray<FIntPoint> ApproachRoute;
        TOptional<FLanding> Landing;
        TOptional<FExit> Exit;

        const FCell* FindCell(FIntPoint Coord) const;
        const FRoom* FindRoom(int32 Index) const;
        const FEdge* FindEdge(FIntPoint A, FIntPoint B) const;
        const FOutsideCell* FindOutsideCell(FIntPoint Coord) const;
        const FOutsideEdge* FindOutsideEdge(FIntPoint A, FIntPoint B) const;
    };

    bool ParsePlan(const FString& Json, FPlan& Out, FString& Error);
    bool Load(const FString& Path, FPlan& Out, FString& Error);

    inline FVector ToWorld(FVector UnityMetres)
    {
        return FVector(UnityMetres.Z, UnityMetres.X, UnityMetres.Y) * 100.0;
    }
}
