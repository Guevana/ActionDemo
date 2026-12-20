#pragma once

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Tests/AutomationEditorCommon.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"

/** 需要截图时可指定独立的 16:9 PIE 视口，不将窗口设置写回用户的编辑器首选项。 */
class FADStartCombatPIECommand final : public IAutomationLatentCommand
{
public:
	virtual bool Update() override
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("ADWidePIE")))
		{
			return FStartPIECommand(false).Update();
		}
		auto* Settings = NewObject<ULevelEditorPlaySettings>(GetTransientPackage());
		Settings->NewWindowWidth = 1280;
		Settings->NewWindowHeight = 720;
		FRequestPlaySessionParams Params;
		Params.EditorPlaySettings = Settings;
		GEditor->RequestPlaySession(Params);
		return true;
	}
};

/** 仅在显式请求时保留人工检查用的渲染帧，不把截图生成当成视觉验收。 */
inline void ADCaptureCombatFrame(const TCHAR* Name)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("ADCaptureCombat")))
	{
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
	}
}

/** RequestEndPlayMap 只排队，不保证下一条自动化命令执行前 PlayWorld 已释放。 */
class FADFinishPIECommand final : public IAutomationLatentCommand
{
public:
	explicit FADFinishPIECommand(FAutomationTestBase* InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		if (!GEditor || (!GEditor->PlayWorld && !GEditor->IsPlaySessionInProgress()))
		{
			return true;
		}
		if (Deadline == 0.0)
		{
			Deadline = FPlatformTime::Seconds() + 30.;
			GEditor->RequestEndPlayMap();
		}
		if (FPlatformTime::Seconds() >= Deadline)
		{
			Test->AddError(TEXT("PIE 未在请求结束后释放 PlayWorld"));
			return true;
		}
		return false;
	}

private:
	FAutomationTestBase* Test;
	double Deadline = 0.0;
};
#endif
