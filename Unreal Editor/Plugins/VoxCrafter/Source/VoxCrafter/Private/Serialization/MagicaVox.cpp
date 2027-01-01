#include "VoxelBlueprintLibrary.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ScopedTransaction.h"

namespace VoxCrafter::Vox
{
    constexpr int32 MaxCells = 262144;
    constexpr int32 MaxBytes = 32 * 1024 * 1024;
    constexpr uint32 Tag(char A, char B, char C, char D)
    {
        return uint32(A) | uint32(B)<<8 | uint32(C)<<16 | uint32(D)<<24;
    }
    constexpr uint32 Magic = Tag('V','O','X',' ');
    constexpr uint32 Main = Tag('M','A','I','N');
    constexpr uint32 Size = Tag('S','I','Z','E');
    constexpr uint32 Cells = Tag('X','Y','Z','I');
    constexpr uint32 Palette = Tag('R','G','B','A');
    constexpr uint32 Origin = Tag('V','C','O','R');

    static uint32 Read(const uint8* P)
    {
        return uint32(P[0]) | uint32(P[1])<<8 | uint32(P[2])<<16 | uint32(P[3])<<24;
    }

    static void Write(TArray<uint8>& Data, uint32 Value)
    {
        for (int32 I=0; I<4; ++I) Data.Add(uint8(Value >> (8*I)));
    }

    static void Chunk(TArray<uint8>& Data, uint32 Id, uint32 Length, uint32 Children=0)
    {
        Write(Data,Id);
        Write(Data,Length);
        Write(Data,Children);
    }

    static void Defaults(TArray<FLinearColor>& Colors)
    {
        int32 Index = 0;
        for (int32 R=255; R>=0; R-=51)
        for (int32 G=255; G>=0; G-=51)
        for (int32 B=255; B>=0; B-=51)
            if (R || G || B) Colors[Index++] = FLinearColor::FromSRGBColor(FColor(R,G,B));
        for (int32 Channel=0; Channel<4; ++Channel)
        for (int32 V : {238,221,187,170,136,119,85,68,34,17})
            Colors[Index++] = FLinearColor::FromSRGBColor(FColor(
                Channel==0 || Channel==3 ? V : 0, Channel==1 || Channel==3 ? V : 0, Channel>=2 ? V : 0));
    }
}

FString UVoxelBlueprintLibrary::ImportVoxFile(UVoxelModel* Model, const FString& FilePath)
{
    using namespace VoxCrafter::Vox;
    if (!IsValid(Model)) return TEXT("No target model.");
    const int64 Bytes = IFileManager::Get().FileSize(*FilePath);
    TArray<uint8> Data;
    if (Bytes < 20 || Bytes > MaxBytes || !FFileHelper::LoadFileToArray(Data,*FilePath) || Data.Num()!=Bytes)
        return TEXT("Cannot read VOX (maximum 32 MiB).");
    const uint8* Base = Data.GetData();
    if (Read(Base)!=Magic || (Read(Base+4)!=150 && Read(Base+4)!=200) || Read(Base+8)!=Main ||
        Read(Base+12)!=0 || Read(Base+16)!=Bytes-20) return TEXT("Invalid VOX 150/200 header.");
    FIntVector Dimensions = FIntVector::ZeroValue, Offset = FIntVector::ZeroValue;
    const uint8* Points = nullptr;
    const uint8* Colors = nullptr;
    uint32 Count = 0;
    bool bOrigin = false;
    for (int64 Pos=20; Pos<Bytes;)
    {
        if (Bytes-Pos<12) return TEXT("Truncated VOX chunk.");
        const uint8* P = Base+Pos;
        const uint32 Id = Read(P), Length = Read(P+4), Children = Read(P+8);
        Pos += 12LL + Length + Children;
        if (Pos>Bytes) return TEXT("Invalid VOX chunk size.");
        P += 12;
        if (Id==Size)
        {
            if (Dimensions.X || Points) return TEXT("Multiple models: export one merged object from MagicaVoxel.");
            if (Length!=12) return TEXT("Invalid SIZE.");
            for (int32 I=0; I<3; ++I)
            {
                const uint32 N = Read(P+4*I);
                if (!N || N>256) return TEXT("VOX dimensions must be 1..256.");
                Dimensions[I] = N;
            }
        }
        else if (Id==Cells)
        {
            if (!Dimensions.X || Points || Length<4) return TEXT("Expected one SIZE/XYZI pair.");
            Count = Read(P);
            if (!Count || Count>MaxCells || Length!=4+4*Count) return TEXT("Expected 1..262144 VOX cells.");
            Points = P+4;
        }
        else if (Id==Palette)
        {
            if (Colors || Length!=1024) return TEXT("Invalid RGBA palette.");
            Colors = P;
        }
        else if (Id==Origin)
        {
            if (bOrigin || Length!=12) return TEXT("Invalid VoxCrafter origin.");
            bOrigin = true;
            for (int32 I=0; I<3; ++I) Offset[I] = int32(Read(P+4*I));
            if (FVector(Offset).GetAbsMax() > (1<<22)) return TEXT("Origin outside grid.");
        }
        else if (Id==Tag('P','A','C','K') && (Length!=4 || Read(P)!=1))
            return TEXT("VOX animation and multiple models are unsupported.");
    }
    if (!Points) return TEXT("Missing XYZI data.");
    FVoxelLayer Layer;
    Layer.Name = TEXT("Vox");
    for (uint32 I=0; I<Count; ++I)
    {
        const auto* P = Points+4*I;
        const FIntVector Local(P[0],P[1],P[2]);
        const FIntVector Cell = Local+Offset;
        if (!P[3] || Local.X>=Dimensions.X || Local.Y>=Dimensions.Y || Local.Z>=Dimensions.Z ||
            FVector(Cell).GetAbsMax()>(1<<22) || Layer.Voxels.Contains(Cell)) return TEXT("Invalid or duplicate VOX cell.");
        Layer.Voxels.Add(Cell,int32(P[3])-1);
    }
    TArray<FLinearColor> NewPalette;
    NewPalette.Init(FLinearColor::Black,256);
    if (!Colors) Defaults(NewPalette);
    else for (int32 I=0; I<255; ++I)
    {
        const auto* P = Colors+4*I;
        NewPalette[I] = FLinearColor::FromSRGBColor(FColor(P[0],P[1],P[2]));
    }
    FScopedTransaction Transaction(NSLOCTEXT("VoxCrafter","ReadVOX","Import MagicaVoxel model"));
    Model->SetFlags(RF_Transactional);
    Model->Modify();
    Model->Layers.Reset();
    Model->Layers.Add(MoveTemp(Layer));
    Model->Palette = MoveTemp(NewPalette);
    Model->PostEditChange();
    return {};
}

FString UVoxelBlueprintLibrary::ExportVoxFile(const UVoxelModel* Model, const FString& FilePath, bool bOverwrite)
{
    using namespace VoxCrafter::Vox;
    if (!IsValid(Model) || !FPaths::GetExtension(FilePath).Equals(TEXT("vox"),ESearchCase::IgnoreCase))
        return TEXT("Expected a model and .vox destination.");
    auto& Files = IFileManager::Get();
    if (!bOverwrite && Files.FileExists(*FilePath)) return TEXT("VOX file already exists.");
    FIntVector Min(MAX_int32), Max(MIN_int32);
    TMap<FIntVector,FColor> Voxels;
    for (const auto& Layer : Model->Layers)
    for (const auto& Cell : Layer.Voxels)
    {
        if (Voxels.Num()>=MaxCells || !Model->Palette.IsValidIndex(Cell.Value) ||
            FVector(Cell.Key).GetAbsMax()>(1<<22) || Voxels.Contains(Cell.Key)) return TEXT("Invalid cells or over 262144 voxels.");
        Min = Min.ComponentMin(Cell.Key);
        Max = Max.ComponentMax(Cell.Key);
        Voxels.Add(Cell.Key,Model->Palette[Cell.Value].ToFColorSRGB());
    }
    if (Voxels.IsEmpty()) return TEXT("Nothing to export.");
    const auto Extent = Max-Min+FIntVector(1);
    if (Extent.GetMax()>256) return TEXT("VOX supports at most 256 cells per axis.");
    TArray<uint8> Data;
    Write(Data,Magic);
    Write(Data,150);
    Chunk(Data,Main,0,24+16+4*Voxels.Num()+1036+24);
    Chunk(Data,Size,12);
    for (int32 I=0; I<3; ++I) Write(Data,Extent[I]);
    Chunk(Data,Cells,4+4*Voxels.Num());
    Write(Data,Voxels.Num());
    TArray<FColor> Colors;
    TArray<FIntVector> Keys;
    Voxels.GenerateKeyArray(Keys);
    Keys.Sort([](const FIntVector& A,const FIntVector& B)
    {
        if (A.Z!=B.Z) return A.Z<B.Z;
        if (A.Y!=B.Y) return A.Y<B.Y;
        return A.X<B.X;
    });
    for (auto Key : Keys)
    {
        const int32 Index = Colors.AddUnique(Voxels.FindChecked(Key));
        if (Index>=255) return TEXT("VOX supports at most 255 distinct colors.");
        for (int32 I=0; I<3; ++I) Data.Add(uint8(Key[I]-Min[I]));
        Data.Add(uint8(Index+1));
    }
    Chunk(Data,Palette,1024);
    for (int32 I=0; I<256; ++I)
    {
        const auto C = Colors.IsValidIndex(I) ? Colors[I] : FColor::Black;
        Data.Add(C.R); Data.Add(C.G); Data.Add(C.B); Data.Add(255);
    }
    // Unknown chunks are skippable. Preserve signed coordinates on a VoxCrafter round trip.
    Chunk(Data,Origin,12);
    for (int32 I=0; I<3; ++I) Write(Data,uint32(Min[I]));
    const FString Temp = FilePath + TEXT(".") + FGuid::NewGuid().ToString() + TEXT(".tmp");
    if (!FFileHelper::SaveArrayToFile(Data,*Temp) || !Files.Move(*FilePath,*Temp,bOverwrite))
    {
        Files.Delete(*Temp);
        return TEXT("Cannot write VOX file.");
    }
    return {};
}
