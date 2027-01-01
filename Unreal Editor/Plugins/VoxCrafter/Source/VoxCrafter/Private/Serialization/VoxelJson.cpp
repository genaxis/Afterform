#include "VoxelBlueprintLibrary.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "ScopedTransaction.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "UObject/StrongObjectPtr.h"

DEFINE_LOG_CATEGORY_STATIC(LogVoxelJson, Log, All);

namespace VoxCrafter::Json
{
    constexpr int32 MaxBytes = 32 * 1024 * 1024;
    constexpr int32 MaxCells = 262144;
    constexpr int32 MaxLayers = 4096;
    constexpr int32 GridLimit = 1 << 22;

    static bool ValidName(const FString& Name)
    {
        if (Name.IsEmpty() || Name.Len() >= NAME_SIZE || Name != Name.TrimStartAndEnd()) return false;
        for (TCHAR C : Name)
        {
            if (C < 32) return false;
        }
        return true;
    }

    // Read the fixed schema directly, without allocating a JSON object for every coordinate.
    class FParser
    {
        TSharedRef<TJsonReader<>> Reader;
        EJsonNotation Token = EJsonNotation::Error;
        TSet<FName> Names;
        TSet<FIntVector> Occupied;
        int32 PaletteCount = 0;
        int32 HighestColor = -1;

        EJsonNotation Next()
        {
            if (!Reader->ReadNext(Token)) Token = EJsonNotation::Error;
            return Token;
        }

        bool Number(double& Value) const
        {
            if (Token != EJsonNotation::Number) return false;
            Value = Reader->GetValueAsNumber();
            return FMath::IsFinite(Value);
        }

        bool Triple(FVector& V)
        {
            if (Token != EJsonNotation::ArrayStart) return false;
            for (int32 I = 0; I < 3; ++I)
            {
                Next();
                if (!Number(V[I])) return false;
            }
            return Next() == EJsonNotation::ArrayEnd;
        }

        bool ReadPalette(UVoxelModel& Out)
        {
            if (Token != EJsonNotation::ArrayStart) return false;
            while (Next() != EJsonNotation::ArrayEnd)
            {
                if (PaletteCount >= 256) return false;
                FLinearColor Color;
                if (Token == EJsonNotation::String)
                {
                    const FString Hex = Reader->GetValueAsString();
                    if (Hex.Len() != 7 || Hex[0] != '#') return false;
                    for (int32 I = 1; I < 7; ++I)
                    {
                        if (!FChar::IsHexDigit(Hex[I])) return false;
                    }
                    Color = FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
                }
                else
                {
                    FVector RGB;
                    if (!Triple(RGB) || RGB.GetMin() < 0 || RGB.GetMax() > 1) return false;
                    Color = FLinearColor(RGB.X, RGB.Y, RGB.Z, 1);
                }
                Out.Palette[PaletteCount++] = Color;
            }
            return PaletteCount > 0;
        }

        FString ReadVoxels(FVoxelLayer& Layer)
        {
            if (Token != EJsonNotation::ArrayStart) return TEXT("voxels must be an array");
            while (Next() != EJsonNotation::ArrayEnd)
            {
                if (Occupied.Num() >= MaxCells) return TEXT("over 262144 voxels");
                int32 Values[4] = {};
                bool bValid = Token == EJsonNotation::ArrayStart;
                for (int32 I = 0; bValid && I < 4; ++I)
                {
                    Next();
                    double Value;
                    bValid = Number(Value) && FMath::Abs(Value) <= GridLimit && Value == int32(Value);
                    if (bValid) Values[I] = int32(Value);
                }
                if (!bValid || Next() != EJsonNotation::ArrayEnd || Values[3] < 0 || Values[3] >= 256)
                {
                    return FString::Printf(TEXT("voxels[%d]: expected integer [x,y,z,color_index] within range"), Layer.Voxels.Num());
                }
                const FIntVector P(Values[0], Values[1], Values[2]);
                bool bDuplicate = false;
                Occupied.Add(P, &bDuplicate);
                if (bDuplicate) return FString::Printf(TEXT("duplicate voxel at %s"), *P.ToString());
                HighestColor = FMath::Max(HighestColor, Values[3]);
                Layer.Voxels.Add(P, Values[3]);
            }
            return {};
        }

        FString ReadLayer(FVoxelLayer& Layer)
        {
            if (Token != EJsonNotation::ObjectStart) return TEXT("expected an object");
            TSet<FString> Seen;
            while (Next() != EJsonNotation::ObjectEnd)
            {
                const FString Key = Reader->GetIdentifier();
                if (Seen.Contains(Key)) return TEXT("duplicate layer field");
                Seen.Add(Key);
                if (Key == TEXT("name") && Token == EJsonNotation::String)
                {
                    const FString Name = Reader->GetValueAsString();
                    if (!ValidName(Name)) return TEXT("invalid layer name");
                    Layer.Name = FName(*Name);
                    if (Layer.Name.IsNone() || Layer.Name == TEXT("Root") || Names.Contains(Layer.Name))
                        return TEXT("duplicate or reserved bone name");
                    Names.Add(Layer.Name);
                }
                else if (Key == TEXT("hidden") && Token == EJsonNotation::Boolean)
                    Layer.bHidden = Reader->GetValueAsBoolean();
                else if (Key == TEXT("locked") && Token == EJsonNotation::Boolean)
                    Layer.bLocked = Reader->GetValueAsBoolean();
                else if (Key == TEXT("parent") && Token == EJsonNotation::String)
                {
                    const FString Parent = Reader->GetValueAsString();
                    if (!ValidName(Parent)) return TEXT("invalid parent");
                    Layer.Parent = FName(*Parent);
                }
                else if (Key == TEXT("pivot"))
                {
                    if (!Triple(Layer.Pivot)) return TEXT("expected pivot [x,y,z]");
                }
                else if (Key == TEXT("voxels"))
                {
                    const FString Error = ReadVoxels(Layer);
                    if (!Error.IsEmpty()) return Error;
                }
                else return TEXT("invalid layer field");
            }
            if (!Seen.Contains(TEXT("name")) || !Seen.Contains(TEXT("voxels"))) return TEXT("missing name or voxels");
            return {};
        }

    public:
        explicit FParser(const FString& Text) : Reader(TJsonReaderFactory<>::Create(Text)) {}

        FString Parse(UVoxelModel& Out)
        {
            Out.Layers.Reset();
            if (Next() != EJsonNotation::ObjectStart) return TEXT("Expected a JSON object.");
            TSet<FString> Seen;
            while (Next() != EJsonNotation::ObjectEnd)
            {
                const FString Key = Reader->GetIdentifier();
                if (Seen.Contains(Key)) return TEXT("Duplicate top-level field.");
                Seen.Add(Key);
                double Value;
                if (Key == TEXT("version"))
                {
                    if (!Number(Value) || Value != 1) return TEXT("Expected version 1.");
                }
                else if (Key == TEXT("voxel_size"))
                {
                    if (!Number(Value) || Value > MAX_flt || float(Value) <= 0) return TEXT("Invalid voxel_size in cm.");
                    Out.VoxelSizeCm = float(Value);
                }
                else if (Key == TEXT("palette"))
                {
                    if (!ReadPalette(Out)) return TEXT("Expected 1..256 #RRGGBB colors or linear RGB triples.");
                }
                else if (Key == TEXT("layers") && Token == EJsonNotation::ArrayStart)
                {
                    while (Next() != EJsonNotation::ArrayEnd)
                    {
                        if (Out.Layers.Num() >= MaxLayers) return TEXT("Over 4096 layers.");
                        const FString Error = ReadLayer(Out.Layers.AddDefaulted_GetRef());
                        if (!Error.IsEmpty()) return FString::Printf(TEXT("layers[%d]: %s"), Out.Layers.Num()-1, *Error);
                    }
                }
                else return FString::Printf(TEXT("Invalid field or syntax at line %u."), Reader->GetLineNumber());
            }
            if (Reader->ReadNext(Token) || !Reader->GetErrorMessage().IsEmpty()) return TEXT("Unexpected input after document.");
            if (Seen.Num() != 4 || Out.Layers.IsEmpty()) return TEXT("Required: version, voxel_size, palette and nonempty layers.");
            if (HighestColor >= PaletteCount) return FString::Printf(TEXT("Color index %d is outside the supplied palette."), HighestColor);
            TArray<int32> Order;
            if (!Out.BoneOrder(Order)) return TEXT("Missing parent or cyclic bone hierarchy.");
            for (const FVoxelLayer& Layer : Out.Layers)
            {
                if (Layer.Pivot.GetAbsMax() * Out.VoxelSizeCm > MAX_flt) return TEXT("Pivot outside mesh range.");
            }
            return {};
        }
    };

    static FString ReadFile(const FString& Path, FString& Text)
    {
        const int64 Size = IFileManager::Get().FileSize(*Path);
        if (Size < 0 || Size > MaxBytes || !FFileHelper::LoadFileToString(Text, *Path))
            return FString::Printf(TEXT("Cannot read JSON file (maximum 32 MiB): %s"), *Path);
        return {};
    }

    static UVoxelModel* LoadForBake(const FString& Path)
    {
        FString Text;
        FString Error = ReadFile(Path, Text);
        UVoxelModel* Model = UVoxelBlueprintLibrary::CreateModel();
        if (Error.IsEmpty()) Error = FParser(Text).Parse(*Model);
        if (Error.IsEmpty()) return Model;
        UE_LOG(LogVoxelJson, Warning, TEXT("%s"), *Error);
        return nullptr;
    }
}

FString UVoxelBlueprintLibrary::ImportJson(UVoxelModel* Model, const FString& Json)
{
    if (!IsValid(Model)) return TEXT("No target model.");
    if (Json.Len() > VoxCrafter::Json::MaxBytes) return TEXT("JSON input too large.");
    UVoxelModel* Parsed = CreateModel();
    const FString Error = VoxCrafter::Json::FParser(Json).Parse(*Parsed);
    if (!Error.IsEmpty()) return Error;
    const FScopedTransaction Transaction(NSLOCTEXT("VoxCrafter", "Import", "Import voxel JSON"));
    Model->SetFlags(RF_Transactional);
    Model->Modify();
    Model->VoxelSizeCm = Parsed->VoxelSizeCm;
    Model->Palette = MoveTemp(Parsed->Palette);
    Model->Layers = MoveTemp(Parsed->Layers);
    Model->PostEditChange();
    return {};
}

FString UVoxelBlueprintLibrary::ExportJson(const UVoxelModel* Model)
{
    using namespace VoxCrafter::Json;
    if (!IsValid(Model) || Model->Layers.IsEmpty() || Model->Layers.Num() > MaxLayers ||
        Model->Palette.Num() != 256 || !FMath::IsFinite(Model->VoxelSizeCm) || Model->VoxelSizeCm <= 0) return {};
    TArray<int32> Order;
    if (!Model->BoneOrder(Order)) return {};
    FString Text;
    auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    Writer->WriteObjectStart();
    Writer->WriteValue(TEXT("version"), 1);
    Writer->WriteValue(TEXT("voxel_size"), double(Model->VoxelSizeCm));
    Writer->WriteArrayStart(TEXT("palette"));
    for (const FLinearColor& Color : Model->Palette)
    {
        const FColor SRGB = Color.ToFColorSRGB();
        if (FLinearColor::FromSRGBColor(SRGB) == Color)
        {
            Writer->WriteValue(TEXT("#") + SRGB.ToHex().Left(6));
        }
        else
        {
            // Preserve picker values that cannot be represented by an 8-bit sRGB swatch.
            Writer->WriteArrayStart();
            Writer->WriteValue(double(Color.R));
            Writer->WriteValue(double(Color.G));
            Writer->WriteValue(double(Color.B));
            Writer->WriteArrayEnd();
        }
    }
    Writer->WriteArrayEnd();
    Writer->WriteArrayStart(TEXT("layers"));
    TSet<FName> Names;
    TSet<FIntVector> Occupied;
    for (const FVoxelLayer& Layer : Model->Layers)
    {
        if (!ValidName(Layer.Name.ToString()) || Layer.Name.IsNone() || Layer.Name == TEXT("Root") ||
            Names.Contains(Layer.Name) || Layer.Pivot.ContainsNaN() ||
            Layer.Pivot.GetAbsMax() * Model->VoxelSizeCm > MAX_flt ||
            Layer.Voxels.Num() > MaxCells - Occupied.Num()) return {};
        Names.Add(Layer.Name);
        Writer->WriteObjectStart();
        Writer->WriteValue(TEXT("name"), Layer.Name.ToString());
        if (Layer.Parent != TEXT("Root")) Writer->WriteValue(TEXT("parent"), Layer.Parent.ToString());
        if (Layer.bHidden) Writer->WriteValue(TEXT("hidden"), true);
        if (Layer.bLocked) Writer->WriteValue(TEXT("locked"), true);
        Writer->WriteArrayStart(TEXT("pivot"));
        for (int32 Axis = 0; Axis < 3; ++Axis) Writer->WriteValue(Layer.Pivot[Axis]);
        Writer->WriteArrayEnd();
        Writer->WriteArrayStart(TEXT("voxels"));
        TArray<FIntVector> Keys;
        Layer.Voxels.GenerateKeyArray(Keys);
        Keys.Sort([](const FIntVector& A, const FIntVector& B)
        {
            if (A.X != B.X) return A.X < B.X;
            if (A.Y != B.Y) return A.Y < B.Y;
            return A.Z < B.Z;
        });
        for (const FIntVector& P : Keys)
        {
            const int32 Index = Layer.Voxels.FindChecked(P);
            if (!Model->Palette.IsValidIndex(Index) || Occupied.Contains(P)) return {};
            Occupied.Add(P);
            Writer->WriteArrayStart();
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                if (FMath::Abs(int64(P[Axis])) > GridLimit) return {};
                Writer->WriteValue(P[Axis]);
            }
            Writer->WriteValue(Index);
            Writer->WriteArrayEnd();
        }
        Writer->WriteArrayEnd();
        Writer->WriteObjectEnd();
    }
    Writer->WriteArrayEnd();
    Writer->WriteObjectEnd();
    return Writer->Close() && FTCHARToUTF8(*Text).Length() <= MaxBytes ? Text : FString();
}

FString UVoxelBlueprintLibrary::ImportJsonFile(UVoxelModel* Model, const FString& FilePath)
{
    FString Text;
    const FString Error = VoxCrafter::Json::ReadFile(FilePath, Text);
    return Error.IsEmpty() ? ImportJson(Model, Text) : Error;
}

FString UVoxelBlueprintLibrary::ExportJsonFile(const UVoxelModel* Model, const FString& FilePath, bool bOverwrite)
{
    if (!FPaths::GetExtension(FilePath).Equals(TEXT("json"), ESearchCase::IgnoreCase)) return TEXT("Expected a .json file.");
    IFileManager& Files = IFileManager::Get();
    if (!bOverwrite && Files.FileExists(*FilePath)) return TEXT("JSON file already exists.");
    const FString Text = ExportJson(Model);
    if (Text.IsEmpty()) return TEXT("Model is invalid or exceeds JSON limits.");
    const FString Temp = FilePath + TEXT(".") + FGuid::NewGuid().ToString() + TEXT(".tmp");
    if (!FFileHelper::SaveStringToFile(Text, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ||
        !Files.Move(*FilePath, *Temp, bOverwrite))
    {
        Files.Delete(*Temp);
        return FString::Printf(TEXT("Cannot write %s"), *FilePath);
    }
    return {};
}

UStaticMesh* UVoxelBlueprintLibrary::BakeStaticMeshFromJsonFile(const FString& FilePath, const FString& PackagePath)
{
    TStrongObjectPtr<UVoxelModel> Model(VoxCrafter::Json::LoadForBake(FilePath));
    return Model.IsValid() ? BakeToStaticMesh(Model.Get(), PackagePath) : nullptr;
}

USkeletalMesh* UVoxelBlueprintLibrary::BakeSkeletalMeshFromJsonFile(const FString& FilePath, const FString& PackagePath)
{
    TStrongObjectPtr<UVoxelModel> Model(VoxCrafter::Json::LoadForBake(FilePath));
    return Model.IsValid() ? BakeToSkeletalMesh(Model.Get(), PackagePath) : nullptr;
}
