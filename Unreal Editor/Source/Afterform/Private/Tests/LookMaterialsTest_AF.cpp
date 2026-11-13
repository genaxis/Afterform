// The materials of the view (2026-11-09: outline, weapon trail, the dithering of M_Surface and M_Voxel) compile for this machine's
// renderer without errors. Run with rendering (-RenderOffscreen): with -nullrhi nothing is compiled and the test only loads them.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Materials/Material.h"
#include "Materials/MaterialParameterCollection.h"
#include "MaterialShared.h"
#include "RHI.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLookMaterialsTest_AF, "Deep.Look.Materials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLookMaterialsTest_AF::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("MPC_Camera exists"), LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Afterform/Materials/MPC_Camera.MPC_Camera")));
	const TCHAR* const Paths[] = {
		TEXT("/Game/Afterform/Materials/M_Outline.M_Outline"),
		TEXT("/Game/Afterform/Materials/M_Trail.M_Trail"),
		TEXT("/Game/Afterform/Materials/M_Surface.M_Surface"),
		TEXT("/Game/Afterform/Art/Materials/M_Voxel.M_Voxel"),
	};
	for (const TCHAR* Path : Paths)
	{
		UMaterial* Material = LoadObject<UMaterial>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s exists"), Path), Material))
		{
			continue;
		}
		if (FApp::CanEverRender())
		{
			FMaterialResource* Resource = Material->GetMaterialResource(GMaxRHIShaderPlatform);
			if (Resource)
			{
				Resource->FinishCompilation();
				for (const FString& Error : Resource->GetCompileErrors())
				{
					AddError(FString::Printf(TEXT("%s: %s"), Path, *Error));
				}
				UE_LOG(LogTemp, Display, TEXT("LookMaterials %s: %d errors"), Path, Resource->GetCompileErrors().Num());
			}
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
