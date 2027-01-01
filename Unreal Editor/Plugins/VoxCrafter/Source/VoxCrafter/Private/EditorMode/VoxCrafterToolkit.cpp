#include "EditorMode/VoxCrafterMode.h"
#include "ContentBrowserModule.h"
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#include "Framework/Application/SlateApplication.h"
#include "IUndoHistoryEditorModule.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "FileHelpers.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "IContentBrowserSingleton.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"
#include "Styling/AppStyle.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Toolkits/BaseToolkit.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Colors/SColorPicker.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Interfaces/IPluginManager.h"
#include "Brushes/SlateImageBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"

#define LOCTEXT_NAMESPACE "VoxCrafterPanel"

namespace VoxCrafter
{
    using FAPI = UVoxelBlueprintLibrary;

    static IContentBrowserSingleton& Browser()
    {
        return FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get();
    }

    static FString ChoosePath(UClass* Class, const FString& Name, const FString& Folder)
    {
        FSaveAssetDialogConfig Config;
        Config.DefaultPath = Folder;
        Config.DefaultAssetName = Name;
        Config.AssetClassNames.Add(Class->GetClassPathName());
        return FPackageName::ObjectPathToPackageName(Browser().CreateModalSaveAssetDialog(Config));
    }

    class SPanelBody final : public SCompoundWidget
    {
        TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
        TArray<TUniquePtr<FSlateVectorImageBrush>> Icons;
        TSharedRef<SHorizontalBox> Row()
        {
            auto Line = SNew(SHorizontalBox);
            Body->AddSlot().AutoHeight().Padding(0,2)[Line];
            return Line;
        }
        void Heading(FText Title)
        {
            Body->AddSlot().AutoHeight().Padding(1,8,0,4)
                [SNew(STextBlock).Font(FAppStyle::GetFontStyle("BoldFont")).Text(Title)];
        }
    public:
        SLATE_BEGIN_ARGS(SPanelBody) {}
        SLATE_END_ARGS()

        void Construct(const FArguments&, UVoxCrafterMode* Owner, EPanel Panel)
        {
            Mode = Owner;
            switch (Panel)
            {
                case EPanel::Tools: BuildTools(); break;
                case EPanel::Layers: BuildLayers(); break;
                case EPanel::Modeling: BuildModeling(); break;
                case EPanel::Palette: BuildPalette(); break;
                case EPanel::Properties: BuildProperties(); BuildFiles(); break;
            }
            ChildSlot.Padding(6)[SNew(SScrollBox)+SScrollBox::Slot()[Body]];
        }
    private:
        int32 Direction=2, Depth=1, Cut=0, EndColor=255, Scale=4, Seed=0;

        void Number(TSharedRef<SHorizontalBox> Line,FText Label,int32& Value,int32 Min,int32 Max)
        {
            Line->AddSlot().FillWidth(1).Padding(1)
            [SNew(SNumericEntryBox<int32>).MinValue(Min).MaxValue(Max)
                .Label()[SNew(STextBlock).Text(Label)]
                .Value_Lambda([&Value]{return TOptional<int32>(Value);})
                .OnValueCommitted_Lambda([&Value,Min,Max](int32 V,ETextCommit::Type){ Value=FMath::Clamp(V,Min,Max); })];
        }

        void Separate(bool bCut)
        {
            if (!Mode->HasLayer()) return;
            int32 Id=Doc()->Layers.Num()+1;
            FName Name;
            do { Name=FName(*FString::Printf(TEXT("Layer_%d"),Id++)); }
            while (Doc()->Layers.ContainsByPredicate([Name](const FVoxelLayer& L){return L.Name==Name;}));
            const int32 NewLayer=bCut ? FAPI::SliceLayer(Doc(),Mode->Layer,Direction,Cut,Name)
                : FAPI::SeparateSelection(Doc(),Mode->Layer,Mode->Selection,Name);
            if (NewLayer==INDEX_NONE)
            {
                Mode->Status=LOCTEXT("SplitFail","Check the layer, selection or cut. A cut must leave cells on both sides.");
                return;
            }
            Mode->SelectLayer(NewLayer);
            Mode->SelectAll();
            Mode->Status=FText::Format(LOCTEXT("Separated","Moved cells into {0}."),FText::FromName(Name));
        }

        void Shade(bool bNoise)
        {
            auto Cells=Mode->Selection;
            const int32 Count=FAPI::ShadeSelection(Doc(),Mode->Layer,Cells,Direction,Mode->Color,EndColor,bNoise ? Scale : 0,Seed);
            if (Count>0) Mode->Selection=MoveTemp(Cells);
            Mode->Status=Count<0 ? LOCTEXT("ShadeFail","Select editable cells. Gradient needs two positions along the axis.")
                : FText::Format(LOCTEXT("Shaded","Recolored {0} cells."),Count);
        }

        void BuildModeling()
        {
            Heading(LOCTEXT("ModelAxis","Axis · extrusion, cut and gradient"));
            auto Axes=Row();
            for (int32 I=0; I<3; ++I)
                Axes->AddSlot().FillWidth(1).Padding(1)
                [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(FString::Chr(TEXT("XYZ")[I])))
                    .ButtonColorAndOpacity_Lambda([this,I]{return Direction==I ? FLinearColor(.04f,.4f,.7f) : FLinearColor::White;})
                    .OnClicked_Lambda([this,I]{ Direction=I; return FReply::Handled(); })];
            auto Faces=Row();
            Number(Faces,LOCTEXT("Depth","Steps ±"),Depth,-256,256);
            Button(Faces,LOCTEXT("Extrude","Extrude"),[this]
            {
                auto Added=FAPI::ExtrudeSelection(Doc(),Mode->Layer,Mode->Selection,Direction,Depth);
                if (Added.IsEmpty()) Mode->Status=LOCTEXT("BlockedFace","Select exposed faces and a nonzero distance. Check for collisions.");
                else
                {
                    Mode->Selection=MoveTemp(Added);
                    Mode->Status=FText::Format(LOCTEXT("Extruded","Added {0} cells."),Mode->Selection.Num());
                }
            });
            auto Split=Row();
            Number(Split,LOCTEXT("PlaneAt","At ≥"),Cut,-4194304,4194304);
            Button(Split,LOCTEXT("Slice","Slice layer"),[this]{Separate(true);});
            Button(Row(),LOCTEXT("Separate","Selection to new layer"),[this]{Separate(false);});
            Heading(LOCTEXT("Shade","Selection · palette colors"));
            auto Colors=Row();
            Colors->AddSlot().FillWidth(1).VAlign(VAlign_Center)
            [SNew(STextBlock).Text_Lambda([this]{return FText::Format(LOCTEXT("Start","Start: {0}"),Mode->Color);})];
            Number(Colors,LOCTEXT("End","End"),EndColor,0,255);
            Button(Row(),LOCTEXT("Gradient","Gradient fill"),[this]{Shade(false);});
            auto Noise=Row();
            Number(Noise,LOCTEXT("Scale","Scale"),Scale,1,4096);
            Number(Noise,LOCTEXT("Seed","Seed"),Seed,-1000000,1000000);
            Button(Row(),LOCTEXT("Noise","Noise paint"),[this]{Shade(true);});
            Heading(LOCTEXT("Clip","Clipboard · XYZ offset"));
            Body->AddSlot().AutoHeight()[SNew(STextBlock).Text_Lambda([]
                {return FText::Format(LOCTEXT("Buffer","{0} copied cells"),FAPI::ClipboardSize());})];
            auto Delta=Row();
            for (int32 I=0; I<3; ++I)
                Number(Delta,FText::FromString(FString::Chr(TEXT("XYZ")[I])),Mode->ClipboardOffset[I],-4194304,4194304);
            auto Clip=Row();
            Button(Clip,LOCTEXT("CopyCells","Copy  Ctrl+C"),[this]{Mode->CopyCells();});
            Button(Clip,LOCTEXT("PasteCells","Paste  Ctrl+V"),[this]{Mode->Combine(EVoxelCombine::Paste);});
            Heading(LOCTEXT("Boolean","Boolean · entire active layer"));
            auto Ops=Row();
            Button(Ops,LOCTEXT("Union","Union"),[this]{ Mode->Combine(EVoxelCombine::Union); });
            Button(Ops,LOCTEXT("Subtract","Subtract"),[this]{ Mode->Combine(EVoxelCombine::Subtract); });
            Button(Ops,LOCTEXT("Intersect","Intersect"),[this]{ Mode->Combine(EVoxelCombine::Intersect); });
            Heading(LOCTEXT("Transactions","Unreal Editor · all assets"));
            Button(Row(),LOCTEXT("History","Open Undo History"),[]
            {
                IUndoHistoryEditorModule::Get().ExecuteOpenUndoHistory();
            });
        }

        void BuildFiles()
        {
            Heading(LOCTEXT("Document","Document"));
            auto Files = SNew(SHorizontalBox);
            Button(Files, LOCTEXT("New","New"), [this] { NewModel(); });
            Button(Files, LOCTEXT("Open","Open"), [this] { OpenModel(); });
            Button(Files, LOCTEXT("Save","Save"), [this] { Mode->Save.ExecuteIfBound(); });
            Button(Files, LOCTEXT("Focus","Focus"), [this] { Mode->Focus(); });
            auto JsonFiles = SNew(SHorizontalBox);
            Button(JsonFiles, LOCTEXT("ImportJson","Import JSON"), [this] { ImportFile(); });
            Button(JsonFiles, LOCTEXT("ExportJson","Export JSON"), [this] { ExportFile(); });
            JsonFiles->AddSlot().AutoWidth().Padding(1)
            [
                SNew(SComboButton).OnGetMenuContent(this, &SPanelBody::JsonMenu)
                .ButtonContent()[SNew(STextBlock).Text(LOCTEXT("JsonBake","Bake JSON"))]
            ];
            auto VoxFiles = SNew(SHorizontalBox);
            Button(VoxFiles, LOCTEXT("ReadVox","Import .vox"), [this] { ImportFile(true); });
            Button(VoxFiles, LOCTEXT("WriteVox","Export .vox"), [this] { ExportFile(true); });
            Body->AddSlot().AutoHeight()[Files];
            Body->AddSlot().AutoHeight()[JsonFiles];
            Body->AddSlot().AutoHeight()[VoxFiles];
            Heading(LOCTEXT("Bake","Bake"));
            Button(Row(), LOCTEXT("Static","Bake to Static Mesh"), [this] { Bake(false); });
            Button(Row(), LOCTEXT("Skeletal","Bake to Skeletal Mesh"), [this] { Bake(true); });
        }

        void BuildTools()
        {
            const FString Dir = IPluginManager::Get().FindPlugin(TEXT("VoxCrafter"))->GetBaseDir()/TEXT("Resources/Tools");
            const FText Names[] = {LOCTEXT("Attach","Attach"), LOCTEXT("Erase","Erase"),
                LOCTEXT("Paint","Paint"), LOCTEXT("Fill","Box Fill"), LOCTEXT("Pick","Pick"),
                LOCTEXT("Sphere","Sphere"), LOCTEXT("Cylinder","Cylinder"), LOCTEXT("Line","Line"),
                LOCTEXT("Flood","Flood Fill"), LOCTEXT("Select","Select"), LOCTEXT("Region","Region")};
            for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
            {
                const EVoxelTool Tool = static_cast<EVoxelTool>(I);
                const FString Filename = Dir / (StaticEnum<EVoxelTool>()->GetNameStringByValue(I)+TEXT(".svg"));
                Icons.Add(MakeUnique<FSlateVectorImageBrush>(Filename,FVector2D(20,20)));
                Body->AddSlot().AutoHeight().Padding(0,1)
                [
                    SNew(SButton).HAlign(HAlign_Fill).ContentPadding(FMargin(6,5))
                    .ToolTipText(FText::FromString(Names[I].ToString() + FString::Printf(TEXT(" [%c]"),TEXT("1234567890B")[I])))
                    .ButtonColorAndOpacity_Lambda([this, Tool]
                    {
                        return Mode->Tool == Tool ? FLinearColor(0.06f,0.42f,0.76f) : FLinearColor::White;
                    })
                    .OnClicked_Lambda([this, Tool] { Mode->SelectTool(Tool); return FReply::Handled(); })
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)[SNew(SImage).Image(Icons.Last().Get())]
                        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(STextBlock).Text(Names[I])]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(FString::Chr(TEXT("1234567890B")[I]))).ColorAndOpacity(FSlateColor::UseSubduedForeground())]
                    ]
                ];
            }
            Heading(LOCTEXT("Radius","Brush radius  [ ]"));
            Row()->AddSlot().FillWidth(1)
            [SNew(SNumericEntryBox<int32>).MinValue(0).MaxValue(7).AllowSpin(true)
                .Value_Lambda([this]{ return TOptional<int32>(Mode->BrushRadius); })
                .OnValueChanged_Lambda([this](int32 R){ Mode->BrushRadius=FMath::Clamp(R,0,7); Mode->RefreshView(); })];
            Heading(LOCTEXT("Gizmo","Gizmo"));
            Button(Row(),LOCTEXT("Translate","Move   W"),[this]{Mode->SetGizmo(1);});
            Button(Row(),LOCTEXT("Rotate","Rotate   E"),[this]{Mode->SetGizmo(2);});
        }

        void BuildProperties()
        {
            Heading(LOCTEXT("Display","Viewport"));
            auto Display = Row();
            Display->AddSlot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SCheckBox).IsChecked_Lambda([this]{return Mode->bGrid ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;})
                .OnCheckStateChanged_Lambda([this](ECheckBoxState V){ Mode->bGrid=V==ECheckBoxState::Checked; Mode->RefreshView(); })
                [SNew(STextBlock).Text(LOCTEXT("ShowGrid","Grid"))]];
            Display->AddSlot().FillWidth(1).Padding(6,0)
            [SNew(SNumericEntryBox<int32>).MinValue(1).MaxValue(256).AllowSpin(true)
                .Label()[SNew(STextBlock).Text(LOCTEXT("Extent","Extent"))]
                .Value_Lambda([this]{return TOptional<int32>(Mode->GridExtent);})
                .OnValueChanged_Lambda([this](int32 V){ Mode->GridExtent=FMath::Clamp(V,1,256); Mode->RefreshView(); })];
            auto Tints = Row();
            for (bool bGrid : {true,false})
            {
                Tints->AddSlot().AutoWidth().VAlign(VAlign_Center)
                    [SNew(SColorBlock).Size(FVector2D(22,18)).Color_Lambda([this,bGrid]{return bGrid ? Mode->GridColor : Mode->Background;})];
                Button(Tints,bGrid ? LOCTEXT("GridColor","Grid color") : LOCTEXT("Background","Background"),[this,bGrid]
                {
                    FColorPickerArgs Args;
                    Args.InitialColor = bGrid ? Mode->GridColor : Mode->Background;
                    Args.bIsModal = Args.bOnlyRefreshOnOk = Args.bClampValue = true;
                    Args.ParentWidget = AsShared();
                    Args.OnColorCommitted = FOnLinearColorValueChanged::CreateLambda([State=Mode,bGrid](FLinearColor C)
                    {
                        if (!State.IsValid()) return;
                        (bGrid ? State->GridColor : State->Background) = C;
                        State->RefreshView();
                    });
                    OpenColorPicker(Args);
                });
            }
            auto Axes = Row();
            Axes->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(LOCTEXT("Mirror","Mirror   "))];
            for (int32 I = 0; I < 3; ++I)
            {
                const int32 Bit = 1 << I;
                Axes->AddSlot().FillWidth(1)
                [
                    SNew(SCheckBox)
                    .IsChecked_Lambda([this, Bit] { return Mode->Mirrors & Bit ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
                    .OnCheckStateChanged_Lambda([this, Bit](ECheckBoxState State)
                    {
                        if (State == ECheckBoxState::Checked) Mode->Mirrors |= Bit;
                        else Mode->Mirrors &= ~Bit;
                        Mode->RefreshView();
                    })
                    [SNew(STextBlock).Text(FText::FromString(FString::Chr(TEXT("XYZ")[I])))]
                ];
            }
            auto Grid = Row();
            Grid->AddSlot().FillWidth(1).Padding(1)
            [
                SNew(SNumericEntryBox<int32>).MinValue(-4194304).MaxValue(4194304)
                .Label()[SNew(STextBlock).Text_Lambda([this]{return FText::FromString(TEXT("Grid ")+FString::Chr(TEXT("XYZ")[Mode->GridAxis()]));})]
                .Value_Lambda([this] { return TOptional<int32>(Mode->PlaneZ); })
                .OnValueCommitted_Lambda([this](int32 Value, ETextCommit::Type)
                {
                    Mode->PlaneZ = Value;
                    Mode->RefreshView();
                })
            ];
            Grid->AddSlot().FillWidth(1).Padding(1)
            [
                SNew(SNumericEntryBox<float>).MinValue(0.01f)
                .Label()[SNew(STextBlock).Text(LOCTEXT("Size","Size cm"))]
                .Value_Lambda([this] { return TOptional<float>(Doc() ? Doc()->VoxelSizeCm : 10); })
                .OnValueCommitted_Lambda([this](float V, ETextCommit::Type) { FAPI::SetVoxelSize(Doc(), V); })
            ];
            auto Selected = Row();
            Selected->AddSlot().FillWidth(1).VAlign(VAlign_Center)
            [SNew(STextBlock).Text_Lambda([this] { return FText::Format(LOCTEXT("Selected","Selected: {0}"),Mode->Selection.Num()); })];
            Button(Selected,LOCTEXT("All","All"),[this] { Mode->SelectAll(); });
            Button(Selected,LOCTEXT("Clear","Clear"),[this] { Mode->Selection.Reset(); Mode->SelectTool(Mode->Tool); });
            Button(Selected,LOCTEXT("DeleteCells","Delete"),[this] { Mode->DeleteSelected(); });
            Heading(LOCTEXT("Offset","Offset / Duplicate layer offset"));
            auto Offset = Row();
            auto Rotate = Row();
            for (int32 I=0; I<3; ++I)
            {
                const FString Axis = FString::Chr(TEXT("XYZ")[I]);
                Offset->AddSlot().FillWidth(1).Padding(1)
                [
                    SNew(SNumericEntryBox<int32>).MinValue(-4194304).MaxValue(4194304)
                    .Label()[SNew(STextBlock).Text(FText::FromString(Axis))]
                    .Value_Lambda([this,I]{ return TOptional<int32>(Mode->Offset[I]); })
                    .OnValueCommitted_Lambda([this,I](int32 V,ETextCommit::Type){ Mode->Offset[I]=V; })
                ];
                Button(Rotate,FText::FromString(Axis+TEXT(" +90°")),[this,I]{ Mode->Transform(FIntVector::ZeroValue,I); });
            }
            auto Move = Row();
            Button(Move,LOCTEXT("Move","Move"),[this]{ Mode->Transform(Mode->Offset); });
            Button(Move,LOCTEXT("Copy","Copy"),[this]{ Mode->Transform(Mode->Offset,-1,true); });
        }
        void BuildLayers()
        {
            Body->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text(LOCTEXT("DropHint","Drag onto a parent bone or Root."))];
            Body->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(148)[MakeLayerTree(Mode.Get())]];
            auto Layers = Row();
            Layers->AddSlot().FillWidth(2)
            [
                SNew(SComboButton).OnGetMenuContent(this, &SPanelBody::LayerMenu)
                .ButtonContent()[SNew(STextBlock).Text_Lambda([this] { return LayerName(); })]
            ];
            Button(Layers, LOCTEXT("Add","+"), [this]
            {
                if (!Doc()) return;
                int32 Suffix = Doc()->Layers.Num() + 1;
                FName Name;
                do { Name = FName(*FString::Printf(TEXT("Layer_%d"), Suffix++)); }
                while (Doc()->Layers.ContainsByPredicate([Name](const FVoxelLayer& L) { return L.Name == Name; }));
                Mode->SelectLayer(FAPI::AddLayer(Doc(), Name));
            });
            Button(Layers, LOCTEXT("Remove","Delete"), [this]
            {
                if (!Doc() || Doc()->Layers.Num() < 2) return;
                if (FMessageDialog::Open(EAppMsgType::YesNo, LOCTEXT("Confirm","Delete this layer and its voxels?")) == EAppReturnType::Yes)
                    FAPI::RemoveLayer(Doc(), Mode->Layer);
            });
            auto Flags = Row();
            for (bool bLock : {false,true})
            {
                Flags->AddSlot().FillWidth(1)
                [
                    SNew(SCheckBox)
                    .IsChecked_Lambda([this,bLock]
                    {
                        if (!Mode->HasLayer()) return ECheckBoxState::Unchecked;
                        const auto& L = Doc()->Layers[Mode->Layer];
                        return (bLock ? L.bLocked : L.bHidden) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
                    })
                    .OnCheckStateChanged_Lambda([this,bLock](ECheckBoxState Value)
                    {
                        if (bLock) FAPI::SetLayerLocked(Doc(),Mode->Layer,Value==ECheckBoxState::Checked);
                        else FAPI::SetLayerHidden(Doc(),Mode->Layer,Value==ECheckBoxState::Checked);
                    })
                    [SNew(STextBlock).Text(bLock ? LOCTEXT("Lock","Locked") : LOCTEXT("Hide","Hidden"))]
                ];
            }
            Button(Flags,LOCTEXT("Duplicate","Duplicate"),[this]{ Mode->Duplicate(); });
            Flags->AddSlot().AutoWidth()
            [
                SNew(SComboButton).OnGetMenuContent(this,&SPanelBody::MergeMenu)
                .ButtonContent()[SNew(STextBlock).Text(LOCTEXT("Merge","Merge into"))]
            ];
            auto Rename = Row();
            Rename->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(LOCTEXT("Name","Name   "))];
            Rename->AddSlot().FillWidth(1)
            [
                SNew(SEditableTextBox).Text_Lambda([this] { return LayerName(); })
                .OnTextCommitted_Lambda([this](const FText& Text, ETextCommit::Type How)
                {
                    if (!Mode->HasLayer() || How == ETextCommit::OnCleared) return;
                    const FString Name = Text.ToString().TrimStartAndEnd();
                    if (Name == LayerName().ToString()) return;
                    if (Name.Len() >= NAME_SIZE || !FAPI::RenameLayer(Doc(), Mode->Layer, FName(*Name)))
                        Mode->Status = LOCTEXT("NameError","Use a unique bone name. Root is reserved.");
                })
            ];
            auto ParentRow = Row();
            ParentRow->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(LOCTEXT("Parent","Parent   "))];
            ParentRow->AddSlot().FillWidth(1)
            [
                SNew(SComboButton).OnGetMenuContent(this, &SPanelBody::ParentMenu)
                .ButtonContent()[SNew(STextBlock).Text_Lambda([this]
                {
                    return Mode->HasLayer() ? FText::FromName(Doc()->Layers[Mode->Layer].Parent) : FText::GetEmpty();
                })]
            ];
            auto Pivot = Row();
            Pivot->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(LOCTEXT("Pivot","Pivot   "))];
            for (int32 I = 0; I < 3; ++I)
            {
                Pivot->AddSlot().FillWidth(1).Padding(1)
                [
                    SNew(SNumericEntryBox<double>)
                    .Label()[SNew(STextBlock).Text(FText::FromString(FString::Chr(TEXT("XYZ")[I])))]
                    .Value_Lambda([this,I] { return TOptional<double>(Mode->HasLayer() ? Doc()->Layers[Mode->Layer].Pivot[I] : 0); })
                    .OnValueCommitted_Lambda([this,I](double V, ETextCommit::Type)
                    {
                        if (!Mode->HasLayer()) return;
                        FVector P = Doc()->Layers[Mode->Layer].Pivot;
                        P[I] = V;
                        FAPI::SetLayerPivot(Doc(), Mode->Layer, P);
                    })
                ];
            }
        }
        void BuildPalette()
        {
            auto Colors = SNew(SUniformGridPanel);
            for (int32 I = 0; I < 256; ++I)
            {
                Colors->AddSlot(I % 16, I / 16)
                [
                    SNew(SBorder).Padding(1).BorderImage(FAppStyle::GetBrush("WhiteBrush"))
                    .BorderBackgroundColor_Lambda([this,I] { return Mode->Color == I ? FLinearColor(0,0.8f,1) : FLinearColor(0.03f,0.03f,0.03f); })
                    [
                        SNew(SColorBlock).Size(FVector2D(13,13)).ToolTipText(FText::AsNumber(I))
                        .Color_Lambda([this,I] { return Swatch(I); })
                        .OnMouseButtonDown_Lambda([this,I](const FGeometry&, const FPointerEvent&)
                        {
                            Mode->Color = I;
                            return FReply::Handled();
                        })
                    ]
                ];
            }
            Body->AddSlot().AutoHeight()[Colors];
            auto ColorRow = Row();
            ColorRow->AddSlot().AutoWidth().Padding(1)
            [SNew(SColorBlock).Size(FVector2D(32,20)).Color_Lambda([this] { return Swatch(Mode->Color); })];
            ColorRow->AddSlot().AutoWidth().Padding(6,0).VAlign(VAlign_Center)
            [SNew(STextBlock).Text_Lambda([this] { return FText::AsNumber(Mode->Color); })];
            Button(ColorRow, LOCTEXT("EditColor","Edit color"), [this]
            {
                FColorPickerArgs Args;
                Args.InitialColor = Swatch(Mode->Color);
                Args.bIsModal = Args.bOnlyRefreshOnOk = Args.bClampValue = true;
                Args.ParentWidget = AsShared();
                Args.OnColorCommitted = FOnLinearColorValueChanged::CreateLambda(
                    [Target = TWeakObjectPtr<UVoxelModel>(Doc()), Index = Mode->Color](FLinearColor C)
                    {
                        FAPI::SetPaletteColor(Target.Get(), Index, C);
                    });
                OpenColorPicker(Args);
            });
        }

    private:
        TWeakObjectPtr<UVoxCrafterMode> Mode;
        UVoxelModel* Doc() const { return Mode.IsValid() ? Mode->Document() : nullptr; }
        FLinearColor Swatch(int32 I) const
        {
            return Doc() && Doc()->Palette.IsValidIndex(I) ? Doc()->Palette[I] : FLinearColor::Black;
        }
        FText LayerName() const
        {
            return Mode->HasLayer() ? FText::FromName(Doc()->Layers[Mode->Layer].Name) : FText::GetEmpty();
        }
        void Button(TSharedRef<SHorizontalBox> Row, FText Label, TFunction<void()> Action)
        {
            Row->AddSlot().FillWidth(1).Padding(1)
            [
                SNew(SButton).HAlign(HAlign_Center).Text(Label)
                .OnClicked_Lambda([this,Action] { if (Mode.IsValid()) Action(); return FReply::Handled(); })
            ];
        }
        TSharedRef<SWidget> MergeMenu()
        {
            FMenuBuilder Menu(true,nullptr);
            for (int32 I=0; Doc() && I<Doc()->Layers.Num(); ++I)
                if (I!=Mode->Layer) Menu.AddMenuEntry(FText::FromName(Doc()->Layers[I].Name),
                    LOCTEXT("MergeTip","Move active cells into this layer and remove the source bone."),
                    FSlateIcon(),FUIAction(FExecuteAction::CreateUObject(Mode.Get(),&UVoxCrafterMode::Merge,I)));
            return Menu.MakeWidget();
        }
        TSharedRef<SWidget> LayerMenu()
        {
            FMenuBuilder Menu(true, nullptr);
            for (int32 I = 0; Doc() && I < Doc()->Layers.Num(); ++I)
            {
                const FVoxelLayer& Layer = Doc()->Layers[I];
                Menu.AddMenuEntry(FText::Format(LOCTEXT("Layer","{0}   ({1})"), FText::FromName(Layer.Name), Layer.Voxels.Num()),
                    FText::GetEmpty(), FSlateIcon(), FUIAction(FExecuteAction::CreateUObject(Mode.Get(), &UVoxCrafterMode::SelectLayer, I)));
            }
            return Menu.MakeWidget();
        }
        TSharedRef<SWidget> ParentMenu()
        {
            FMenuBuilder Menu(true, nullptr);
            auto Add = [&](FName Name)
            {
                Menu.AddMenuEntry(FText::FromName(Name), FText::GetEmpty(), FSlateIcon(),
                    FUIAction(FExecuteAction::CreateLambda([Owner = Mode, Name]
                    {
                        if (!Owner.IsValid() || !Owner->HasLayer()) return;
                        if (Owner->Document()->Layers[Owner->Layer].Parent == Name) return;
                        Owner->Status = FAPI::SetLayerParent(Owner->Document(), Owner->Layer, Name)
                            ? LOCTEXT("Attached","Parent updated.") : LOCTEXT("Cycle","A bone cannot parent its ancestor.");
                    })));
            };
            Add(TEXT("Root"));
            for (int32 I = 0; Doc() && I < Doc()->Layers.Num(); ++I)
                if (I != Mode->Layer) Add(Doc()->Layers[I].Name);
            return Menu.MakeWidget();
        }
        void NewModel()
        {
            const FString Path = ChoosePath(UVoxelModel::StaticClass(), TEXT("VM_Model"), TEXT("/Game/VoxCrafter"));
            if (Path.IsEmpty()) return;
            if (UVoxelModel* Model = FAPI::SaveModelAs(FAPI::CreateModel(), Path))
            {
                GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Model);
            }
            else Mode->Status = LOCTEXT("CreateFailed","Choose an unused path under /Game/.");
        }
        void OpenModel()
        {
            FOpenAssetDialogConfig Config;
            Config.DefaultPath = TEXT("/Game/VoxCrafter");
            Config.AssetClassNames.Add(UVoxelModel::StaticClass()->GetClassPathName());
            const auto Assets = Browser().CreateModalOpenAssetDialog(Config);
            if (Assets.IsEmpty()) return;
            GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Assets[0].GetAsset());
        }
        FString JsonPath(bool bSave, bool bVox = false)
        {
            IDesktopPlatform* Desktop = FDesktopPlatformModule::Get();
            if (!Desktop) return {};
            const void* Parent = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared());
            const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
            const FString Filter = bVox ? TEXT("MagicaVoxel (*.vox)|*.vox") : TEXT("VoxCrafter JSON (*.json)|*.json");
            const FString Extension = bVox ? TEXT(".vox") : TEXT(".json");
            TArray<FString> Paths;
            const bool bPicked = bSave
                ? Desktop->SaveFileDialog(Parent, TEXT("Export model"), Folder, Doc()->GetName() + Extension, Filter, 0, Paths)
                : Desktop->OpenFileDialog(Parent, TEXT("Import model"), Folder, TEXT(""), Filter, 0, Paths);
            if (!bPicked || Paths.IsEmpty()) return {};
            if (bSave && FPaths::GetExtension(Paths[0]).IsEmpty()) Paths[0] += Extension;
            return Paths[0];
        }
        void ImportFile(bool bVox = false)
        {
            const FString File = JsonPath(false,bVox);
            if (File.IsEmpty()) return;
            if (!Doc()) return;
            if ((Doc()->IsAsset() || Mode->bModified) && FMessageDialog::Open(EAppMsgType::YesNo, LOCTEXT("Replace",
                "Replace this document, including locked and hidden layers? You can undo the import.")) != EAppReturnType::Yes) return;
            const FString Error = bVox ? FAPI::ImportVoxFile(Doc(),File) : FAPI::ImportJsonFile(Doc(), File);
            if (!Error.IsEmpty())
            {
                Mode->Status = FText::FromString(Error);
                return;
            }
            Mode->SelectLayer(0);
            Mode->Focus();
            Mode->Status = FText::Format(LOCTEXT("LoadedJson","Imported {0}"), FText::FromString(FPaths::GetCleanFilename(File)));
        }
        void ExportFile(bool bVox = false)
        {
            if (!Doc())
            {
                Mode->Status = LOCTEXT("NoExport","Open a model before exporting.");
                return;
            }
            const FString File = JsonPath(true,bVox);
            if (File.IsEmpty()) return;
            if (bVox && Doc()->Layers.Num()>1 && FMessageDialog::Open(EAppMsgType::YesNo, LOCTEXT("Flatten",
                "Export all layers, including hidden ones, as one VOX object? Use JSON to preserve layers and bones.")) != EAppReturnType::Yes) return;
            const bool bExists = IFileManager::Get().FileExists(*File);
            if (bExists && FMessageDialog::Open(EAppMsgType::YesNo,
                LOCTEXT("OverwriteFile","Replace the existing file?")) != EAppReturnType::Yes) return;
            const FString Error = bVox ? FAPI::ExportVoxFile(Doc(),File,bExists) : FAPI::ExportJsonFile(Doc(), File, bExists);
            Mode->Status = Error.IsEmpty() ? LOCTEXT("ExportedFile","Model exported.") : FText::FromString(Error);
        }
        TSharedRef<SWidget> JsonMenu()
        {
            FMenuBuilder Menu(true, nullptr);
            Menu.AddMenuEntry(LOCTEXT("JsonStatic","JSON to Static Mesh"), FText::GetEmpty(), FSlateIcon(),
                FUIAction(FExecuteAction::CreateSP(this, &SPanelBody::BakeFile, false)));
            Menu.AddMenuEntry(LOCTEXT("JsonSkeletal","JSON to Skeletal Mesh"), FText::GetEmpty(), FSlateIcon(),
                FUIAction(FExecuteAction::CreateSP(this, &SPanelBody::BakeFile, true)));
            return Menu.MakeWidget();
        }
        void BakeFile(bool bRig)
        {
            const FString File = JsonPath(false);
            if (File.IsEmpty()) return;
            const FString Path = ChoosePath(bRig ? USkeletalMesh::StaticClass() : UStaticMesh::StaticClass(),
                (bRig ? TEXT("SK_") : TEXT("SM_")) + FPaths::GetBaseFilename(File), TEXT("/Game/VoxCrafter/Meshes"));
            if (Path.IsEmpty()) return;
            UObject* Asset = bRig ? static_cast<UObject*>(FAPI::BakeSkeletalMeshFromJsonFile(File, Path))
                                  : static_cast<UObject*>(FAPI::BakeStaticMeshFromJsonFile(File, Path));
            ShowResult(Asset, bRig, Path);
        }
        void Bake(bool bRig)
        {
            if (!Doc()) return;
            const FString Path = ChoosePath(bRig ? USkeletalMesh::StaticClass() : UStaticMesh::StaticClass(),
                (bRig ? TEXT("SK_") : TEXT("SM_")) + Doc()->GetName(), TEXT("/Game/VoxCrafter/Meshes"));
            if (Path.IsEmpty()) return;
            UObject* Asset = bRig ? static_cast<UObject*>(FAPI::BakeToSkeletalMesh(Doc(), Path))
                                  : static_cast<UObject*>(FAPI::BakeToStaticMesh(Doc(), Path));
            ShowResult(Asset, bRig, Path);
        }
        void ShowResult(UObject* Asset, bool bRig, const FString& Path)
        {
            if (!Asset)
            {
                Mode->Status = LOCTEXT("BakeFailed","Bake failed. See Output Log.");
                return;
            }
            Mode->Status = FText::FromString(Path);
            GEditor->SyncBrowserToObject(Asset);
            if (bRig) GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Asset);
        }
    };

    TSharedRef<SWidget> MakePanel(UVoxCrafterMode* Mode, EPanel Panel)
    {
        return SNew(SPanelBody, Mode, Panel);
    }

    FString ChooseModelPath()
    {
        return ChoosePath(UVoxelModel::StaticClass(), TEXT("VM_Model"), TEXT("/Game/VoxCrafter"));
    }
}

#undef LOCTEXT_NAMESPACE
