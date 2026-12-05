// The walking-mode interface: the holographic map, the top-left bar, Hide UI, the settings panel and the performance
// overlay, all in Slate, styled in the Android edition's holographic blues.
#include "UI/ADPHUD.h"
#include "Chatterbox.h"
#include "RollerDoor.h"
#include "TalkCamera.h"
#include "SiteTrees.h"
#include "DepartureBelts.h"
#include "PaxFlow.h"
#include "PaxProps.h"
#include "PaxAnimInstance.h"
static bool GTourTracking = false;   // (the tug tour's tracking camera has a subject this frame)
#include "Tugs.h"
#include "GeoFrame.h"
#include "UI/SSiteChoice.h"
#include "Site.h"
#include "ADPFov.h"
#include "BaggageBelts.h"
#include "Effects.h"
#include "Adverts.h"
#include "GroundQuality.h"
#include "JetwayRigs.h"
#include "ADPAnimations.h"
#include "Sim/ADPMaint.h"
#include "People.h"
#include "TerminalPlan.h"
#include "Pets.h"
#include "ADPGameMode.h"
#include "GameFramework/Character.h"
#include "Escalators.h"
#include "StressWalk.h"
#include "PerfViews.h"
#include "GameCursor.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Layout/SScrollBox.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "PerfLog.h"
#include "Components/CapsuleComponent.h"
#include "FireTruck.h"
#include "GSE.h"
#include "ServiceDrive.h"
#include "WashHose.h"
#include "InteractOutline.h"
#include "Seats.h"
#include "DoorPanelUse.h"
#include "VehicleControls.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "DroneCam.h"
#include "UI/TitleBg.h"
#include "ADPLog.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "TowerADC.h"
#include "Hangar.h"
#include "HangarTow.h"
#include "FireStation.h"
#include "TownBuildings.h"
#include "Airfield.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UI/SHoloMap.h"
#include "UI/MapTrace.h"
#include "Engine/TextureRenderTarget2D.h"
#include "IImageWrapperModule.h"
#include "IImageWrapper.h"
#include "UI/SProgressText.h"
#include "UI/GameView.h"
#include "UI/ADPBridge.h"
#include "UI/InputGlyphs.h"
#include "UI/SDragBox.h"
#include "UI/TalkCard.h"
#include "SunClock.h"
#include "Wardrobe.h"
#include "Engine/PostProcessVolume.h"
#include "Globe.h"
#include "ADPWalker.h"
#include "LightMasts.h"
#include "WalkAnywhere.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Components/VolumetricCloudComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "TerminalPlan.h"
#include "RoadSigns.h"
#include "TerminalProps.h"
#include "RoadNetwork.h"
#include "Coaches.h"
#include "CoachIKTest.h"
#include "Engine/OverlapResult.h"
#include "OpsMonitors.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SWindow.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <shobjidl.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/InputComponent.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Puddles.h"
#include "GrassField.h"
#include "RenderCore.h"
#include "RHI.h"
#include "FlightViewer.h"
#include "CharacterCreate.h"
#include "TerrainPacks.h"
#include "Components/LocalLightComponent.h"
#include "ADPFrameGen.h"
#include "JetwayHmi.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"
#include "RHI.h"
#include "Scalability.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
// (every test run's end says where it came from, in the log)
#define ADP_SHOT_EXIT() do { ADP_LOG(TEXT("Test run: exit at ADPHUD.cpp line %d"), __LINE__); FGenericPlatformMisc::RequestExit(false); } while (0)
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "SWebBrowser.h"
#include "TerminalDoors.h"
#include "BabylonModel.h"
#include "EngineUtils.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#pragma region The gamepad in the menus
// While the menus are in front, the controller is theirs: its buttons and sticks are read here (before anything else
// sees them) and handed to the page as a standard gamepad, so the menus' own controller code (the pointer, the d-pad
// jumps, Cross / A to click, Circle / B back, the shoulder buttons for the pages) works as on the phone. Y / Triangle
// goes back to the 3D airport. Nothing reaches the walker meanwhile (no walking about behind the menus).
class FADPPadToMenus : public IInputProcessor
{
public:
	TWeakObjectPtr<AADPHUD> Hud;
	float Buttons[17] = {};
	float Axes[4] = {};
	bool bDirty = false;

	static int32 IndexOf(const FKey& K)
	{
		// the standard gamepad's order (the W3C mapping); the triggers come as axes below
		static const FKey Order[17] = {EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left,
			EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Invalid, EKeys::Invalid,
			EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right, EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick,
			EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Invalid};
		for (int32 i = 0; i < 17; ++i) if (Order[i].IsValid() && Order[i] == K) return i;
		return INDEX_NONE;
	}
	bool Menus() const { const AADPHUD* H = Hud.Get(); return H && H->MenusOpen(); }
	// talking to someone: the d-pad and A choose, B closes; the arrows, Enter and the numbers do the same on the keyboard
	TSet<FKey> TalkDown; bool bStick = false;
	STalkCard* Talk() const { const AADPHUD* H = Hud.Get(); return H ? H->TalkNow() : nullptr; }
	static bool TalkKey(STalkCard& T, const FKeyEvent& E)
	{
		const FKey K = E.GetKey(); const bool bOnce = !E.IsRepeat();
		if (K == EKeys::Gamepad_DPad_Up || K == EKeys::Up) { T.Step(-1, K.IsGamepadKey()); return true; }
		if (K == EKeys::Gamepad_DPad_Down || K == EKeys::Down) { T.Step(1, K.IsGamepadKey()); return true; }
		if (K == EKeys::Gamepad_FaceButton_Bottom || K == EKeys::Enter) { if (bOnce) T.Take(K.IsGamepadKey()); return true; }
		if (K == EKeys::Gamepad_FaceButton_Right) { if (bOnce) T.Shut(true); return true; }
		static const FKey Num[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight};
		for (int32 i = 0; i < UE_ARRAY_COUNT(Num); ++i) if (K == Num[i]) { if (bOnce) T.TakeNumber(i); return true; }
		// (the controller's other buttons do nothing meanwhile; X ends the talk as E does, and the menu buttons are the game's)
		return K == EKeys::Gamepad_FaceButton_Top || K == EKeys::Gamepad_DPad_Left || K == EKeys::Gamepad_DPad_Right || K == EKeys::Gamepad_LeftShoulder || K == EKeys::Gamepad_RightShoulder;
	}
	void Clear() { for (float& B : Buttons) B = 0; for (float& A : Axes) A = 0; bDirty = true; }

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) override
	{
		// your phone or tablet in hand or up close: Esc / Circle always puts it down (owner, 2026-11-19) - caught here,
		// before the device's page (which would take Esc as its own Back)
		if ((E.GetKey() == EKeys::Escape || E.GetKey() == EKeys::Gamepad_FaceButton_Right) && !E.IsRepeat())
			if (AADPHUD* H = Hud.Get()) if (!H->MenusOpen() && H->HoldingDevice()) { H->DevicesDown(); return true; }
		if (STalkCard* T = Talk()) if (TalkKey(*T, E)) { TalkDown.Add(E.GetKey()); return true; }
		if (!E.GetKey().IsGamepadKey() || !Menus()) return false;
		if (E.GetKey() == EKeys::Gamepad_FaceButton_Top)
		{
			if (!E.IsRepeat()) if (AADPHUD* H = Hud.Get()) H->LeaveMenus();
			return true;
		}
		const int32 I = IndexOf(E.GetKey());
		if (I != INDEX_NONE && !E.IsRepeat()) { Buttons[I] = 1; bDirty = true; }
		return true;
	}
	virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& E) override
	{
		if (TalkDown.Remove(E.GetKey()) > 0) return true;   // (its press was the talk card's)
		if (!E.GetKey().IsGamepadKey()) return false;
		const int32 I = IndexOf(E.GetKey());
		if (I != INDEX_NONE && Buttons[I] != 0) { Buttons[I] = 0; bDirty = true; }
		return Menus();
	}
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& E) override
	{
		const FKey K = E.GetKey();
		// talking: the left stick goes up and down the choices
		if (K == EKeys::Gamepad_LeftX || K == EKeys::Gamepad_LeftY)
			if (STalkCard* T = Talk())
			{
				const float Y = E.GetAnalogValue();
				if (K == EKeys::Gamepad_LeftY)
				{
					if (FMath::Abs(Y) < 0.3f) bStick = false;
					else if (FMath::Abs(Y) > 0.6f && !bStick) { bStick = true; T->Step(Y > 0.f ? -1 : 1, true); }
				}
				return true;
			}
		float* To = nullptr; float V = E.GetAnalogValue();
		if (K == EKeys::Gamepad_LeftX) To = &Axes[0];
		else if (K == EKeys::Gamepad_LeftY) { To = &Axes[1]; V = -V; }   // the web's sticks: down is +1
		else if (K == EKeys::Gamepad_RightX) To = &Axes[2];
		else if (K == EKeys::Gamepad_RightY) { To = &Axes[3]; V = -V; }
		else if (K == EKeys::Gamepad_LeftTriggerAxis) To = &Buttons[6];
		else if (K == EKeys::Gamepad_RightTriggerAxis) To = &Buttons[7];
		if (!To) return false;
		if (FMath::Abs(*To - V) > 0.01f) { *To = V; bDirty = true; }
		return Menus();
	}
	// the middle mouse button frees the pointer or gives the view back: caught here, before any widget can take it
	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent& E) override
	{
		if (E.GetEffectingButton() != EKeys::MiddleMouseButton) return false;
		AADPHUD* H = Hud.Get();
		if (!H || H->MenusOpen()) return false;
		H->TogglePointer();
		return true;
	}
	virtual const TCHAR* GetDebugName() const override { return TEXT("ADPPadToMenus"); }
};
#pragma endregion

#pragma region Look
namespace
{
	const FLinearColor Panel(0.024f, 0.094f, 0.17f, 0.88f);
	const FSlateColor Ink(FLinearColor(0.75f, 0.92f, 1.f));
	FSlateFontInfo Font(int32 Size, const char* Kind = "Bold") { return FCoreStyle::GetDefaultFontStyle(Kind, Size); }

	// while the Settings panel is built its options take the creator's neon look (owner, 2026-11-16)
	bool GNeonUI = false;
	FString GNeonLastHead;            // the section the last caption opened ("" at the top of a category)
	bool GNeonNoDividers = false;
	TSharedRef<SWidget> NeonButtonW(const FString& Label, TFunction<void()> Click);
	TSharedRef<SWidget> NeonCaptionW(const FString& Words);
	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> Click)
	{
		if (GNeonUI) return NeonButtonW(Label, Click);
		return SNew(SButton)
			.ButtonColorAndOpacity(FLinearColor(0.05f, 0.2f, 0.36f, 0.9f))
			.ContentPadding(FMargin(10, 4))
			.OnClicked_Lambda([Click]() { Click(); return FReply::Handled(); })
			[SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(9)).ColorAndOpacity(Ink)];
	}
	TSharedRef<SWidget> BigButton(const FString& Label, TFunction<void()> Click, bool bLit = false)
	{
		return SNew(SButton)
			.ButtonColorAndOpacity(bLit ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f))
			.ContentPadding(FMargin(16, 9))
			.OnClicked_Lambda([Click]() { Click(); return FReply::Handled(); })
			[SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(13)).ColorAndOpacity(Ink)];
	}
	TSharedRef<SWidget> Caption(const FString& Words)
	{
		if (GNeonUI) return NeonCaptionW(Words);
		return SNew(STextBlock).Text(FText::FromString(Words)).Font(Font(10)).ColorAndOpacity(Ink);
	}

	// ---- the voice cache (Settings > Sound; owner 12-01: capped, its folder chosen, Chatterbox.h)
	FString GVoiceCacheMsg;       // (the last change's result, shown under the setting)
	FString GVoiceCachePending;   // (a folder the cache could not be moved to: "Start empty there" offered)

	FString GbText(int64 Bytes)
	{
		if (Bytes < 0) return TEXT("?");
		if (Bytes < 1024ll * 1048576) return FString::Printf(TEXT("%.0f MB"), Bytes / 1048576.0);
		return FString::Printf(TEXT("%.1f GB"), Bytes / 1073741824.0).Replace(TEXT(".0 GB"), TEXT(" GB"));
	}

	/** Windows' own folder picker (the game's window its owner); false = cancelled or not on Windows. */
	bool PickFolder(const FString& Start, FString& Out)
	{
#if PLATFORM_WINDOWS
		bool bOk = false;
		const HRESULT Hc = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
		IFileOpenDialog* Dlg = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Dlg))) && Dlg)
		{
			DWORD Opt = 0; Dlg->GetOptions(&Opt);
			Dlg->SetOptions(Opt | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
			Dlg->SetTitle(TEXT("Voice cache folder"));
			IShellItem* At = nullptr;
			if (SUCCEEDED(SHCreateItemFromParsingName(*FPaths::ConvertRelativePathToFull(Start).Replace(TEXT("/"), TEXT("\\")), nullptr, IID_PPV_ARGS(&At))) && At) { Dlg->SetFolder(At); At->Release(); }
			HWND Owner = nullptr;
			if (GEngine && GEngine->GameViewport)
				if (TSharedPtr<SWindow> Win = GEngine->GameViewport->GetWindow())
					if (Win->GetNativeWindow().IsValid()) Owner = (HWND)Win->GetNativeWindow()->GetOSWindowHandle();
			if (SUCCEEDED(Dlg->Show(Owner)))
			{
				IShellItem* It = nullptr;
				if (SUCCEEDED(Dlg->GetResult(&It)) && It)
				{
					PWSTR Path = nullptr;
					if (SUCCEEDED(It->GetDisplayName(SIGDN_FILESYSPATH, &Path)) && Path) { Out = Path; CoTaskMemFree(Path); bOk = true; }
					It->Release();
				}
			}
			Dlg->Release();
		}
		if (SUCCEEDED(Hc)) CoUninitialize();
		return bOk;
#else
		return false;
#endif
	}

	void MoveVoiceCache(const FString& Dir, bool bMove)
	{
		FString Why;
		if (ADPChatterbox::SetCacheFolder(Dir, bMove, Why)) { GVoiceCacheMsg = Why; GVoiceCachePending.Reset(); return; }
		GVoiceCacheMsg = FString::Printf(TEXT("Could not move the cache: %s"), *Why);
		GVoiceCachePending = bMove ? Dir : FString();   // (moving failed: starting empty there is offered)
		ADP_WARN(TEXT("Settings: voice cache not moved to %s - %s"), *Dir, *Why);
	}
	// the title screen's own look (Content/Web/styles.css, owner 2026-11-12): dark purple glass, a faint blue edge, cyan and
	// pink neon, the Audiowide lettering (Content/Fonts, OFL)
	namespace Neon
	{
		const FLinearColor Glass(0.012f, 0.008f, 0.045f, 0.94f);
		const FLinearColor Edge(0.28f, 0.52f, 1.f, 0.32f);
		const FLinearColor Cyan(0.207f, 0.94f, 1.f);
		const FLinearColor Pink(1.f, 0.247f, 0.72f);
		const FLinearColor Paper(0.93f, 0.91f, 1.f);
		const FLinearColor BarFill(0.055f, 0.04f, 0.157f, 0.72f);
		const FLinearColor BarLit(0.62f, 0.12f, 0.45f, 0.85f);
		FSlateFontInfo Face(int32 Size, int32 Spacing = 60)
		{
			static const FString Path = FPaths::ProjectContentDir() / TEXT("Fonts/Audiowide-Regular.ttf");
			static const bool bHave = FPaths::FileExists(Path);
			FSlateFontInfo F = bHave ? FSlateFontInfo(Path, Size) : Font(Size);
			F.LetterSpacing = Spacing;
			return F;
		}
		TSharedRef<SWidget> Panel(TSharedRef<SWidget> In, float Pad = 22.f)
		{
			return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Edge).Padding(1)
				[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Glass).Padding(Pad)[In]];
		}
		/** A menu bar as on the title screen: a cyan stripe at its left, pink and lit when it is the one chosen. */
		TSharedRef<SWidget> Bar(const FString& Label, TFunction<void()> Click, bool bLit = false, int32 Size = 13)
		{
			return SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0)
				.OnClicked_Lambda([Click]() { Click(); return FReply::Handled(); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(3)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(bLit ? Pink : FLinearColor(Cyan.R, Cyan.G, Cyan.B, 0.6f))]]
					+ SHorizontalBox::Slot().FillWidth(1)
					[
						SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(bLit ? BarLit : BarFill).Padding(FMargin(16, 9))
						[SNew(STextBlock).Text(FText::FromString(Label.ToUpper())).Font(Face(Size, bLit ? 140 : 80)).ColorAndOpacity(bLit ? FLinearColor::White : Paper)]
					]
				];
		}
		TSharedRef<SWidget> Small(const FString& Words, const FLinearColor& Col = Cyan)
		{
			return SNew(STextBlock).Text(FText::FromString(Words.ToUpper())).Font(Face(9, 400)).ColorAndOpacity(Col);
		}
	}
	// the neon option button: a dark glass plate with a thin cyan edge, pink and lit under the mouse (Slate's own
	// hover state, so it answers at once)
	const FButtonStyle& NeonButtonStyle()
	{
		static const FButtonStyle S = []()
		{
			FButtonStyle B = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
			B.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.03f, 0.02f, 0.10f, 0.92f), 4.f, FLinearColor(Neon::Cyan.R, Neon::Cyan.G, Neon::Cyan.B, 0.5f), 1.f));
			B.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.20f, 0.05f, 0.24f, 0.96f), 4.f, Neon::Pink, 1.5f));
			B.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.38f, 0.08f, 0.32f, 1.f), 4.f, FLinearColor(1.f, 0.5f, 0.85f), 1.5f));
			B.SetNormalPadding(FMargin(0)); B.SetPressedPadding(FMargin(0));
			return B;
		}();
		return S;
	}
	TSharedRef<SWidget> NeonButtonW(const FString& Label, TFunction<void()> Click)
	{
		return SNew(SButton).ButtonStyle(&NeonButtonStyle()).ContentPadding(FMargin(12, 6))
			.OnClicked_Lambda([Click]() { Click(); return FReply::Handled(); })
			[SNew(STextBlock).Text(FText::FromString(Label.ToUpper())).Font(Neon::Face(9, 70)).ColorAndOpacity(Neon::Paper)];
	}
	TSharedRef<SWidget> NeonCaptionW(const FString& Words)
	{
		TSharedRef<SWidget> T = SNew(STextBlock).Text(FText::FromString(Words)).Font(Neon::Face(10, 30)).ColorAndOpacity(Neon::Cyan).AutoWrapText(true);
		FString Head = Words; int32 C; if (Head.FindChar(TEXT(':'), C)) Head.LeftInline(C); else if (Head.FindChar(TEXT(' '), C)) Head.LeftInline(C);
		const bool bDivide = !GNeonNoDividers && !GNeonLastHead.IsEmpty() && Head != GNeonLastHead;
		GNeonLastHead = Head;
		if (!bDivide) return T;
		// a thin line, cyan fading at both ends, with room round it
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 12)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1)[SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(Neon::Cyan.R, Neon::Cyan.G, Neon::Cyan.B, 0.08f))]]
				+ SHorizontalBox::Slot().FillWidth(4)[SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(Neon::Cyan.R, Neon::Cyan.G, Neon::Cyan.B, 0.22f))]]
				+ SHorizontalBox::Slot().FillWidth(1)[SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(Neon::Cyan.R, Neon::Cyan.G, Neon::Cyan.B, 0.08f))]]
			]
			+ SVerticalBox::Slot().AutoHeight()[T];
	}
	UGameUserSettings* Prefs() { return GEngine ? GEngine->GetGameUserSettings() : nullptr; }
	void Save(UGameUserSettings* S) { if (S) { S->ApplySettings(false); S->SaveSettings(); } }
	// (owner 2026-11-21: a choice row shows which one is ACTIVE - the chosen button lit: a bright cyan frame round it and
	//  its label in cyan, the others plain)
	TSharedRef<SWidget> ChoiceButton(const FString& Label, TFunction<void()> Click, TFunction<bool()> IsOn)
	{
		return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(2.f)
			.BorderBackgroundColor_Lambda([IsOn]() { return IsOn() ? FLinearColor(Neon::Cyan.R, Neon::Cyan.G, Neon::Cyan.B, 0.95f) : FLinearColor(0, 0, 0, 0); })
			[
				SNew(SButton).ButtonStyle(&NeonButtonStyle()).ContentPadding(FMargin(12, 6))
				.OnClicked_Lambda([Click]() { Click(); return FReply::Handled(); })
				[SNew(STextBlock).Text(FText::FromString(Label.ToUpper())).Font(Neon::Face(9, 70))
					.ColorAndOpacity_Lambda([IsOn]() { return IsOn() ? FSlateColor(Neon::Cyan) : FSlateColor(Neon::Paper); })]
			];
	}
}
#pragma endregion

#pragma region Setup

void AADPHUD::BeginPlay()
{
	// the thin glow round what you can use (InteractOutline.h)
	if (UWorld* W = GetWorld()) { W->SpawnActor<AInteractOutline>(); W->SpawnActor<ASeats>(); W->SpawnActor<ADoorPanelUse>(); AADPPeople::Get(W); }
	Super::BeginPlay();
	Current = this;
	// the world loaded again for a new career at another site (SSiteChoice): it goes on once the menus are up
	{ bool bNext = false; GConfig->GetBool(TEXT("ADP.Site"), TEXT("NewCareerNext"), bNext, GGameUserSettingsIni);
	  if (bNext) { GConfig->SetBool(TEXT("ADP.Site"), TEXT("NewCareerNext"), false, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); ResumeNewGameAt = 0.f; } }
	// indoors the shadows are lifted: where the lamps don't reach it is only about a quarter dark (the owner's choice,
	// 2026-11-09), so the whole building can be seen; the lit areas still stand out (the lamps aren't made brighter)
	if ((Indoor = GetWorld()->SpawnActor<APostProcessVolume>()) != nullptr)
	{
		Indoor->bUnbound = true;
		Indoor->Priority = 5.f;
		Indoor->BlendWeight = 0.f;
		FPostProcessSettings& S = Indoor->Settings;
		// (2026-11-10: less washed out in the gates: a little less lift and leak, more contact shading)
		S.bOverride_LumenSkylightLeaking = true; S.LumenSkylightLeaking = 0.f;   // (the sky light is really on since 2026-11-23: no sky through the walls)
		S.bOverride_IndirectLightingIntensity = true; S.IndirectLightingIntensity = 1.25f;
		S.bOverride_AmbientOcclusionIntensity = true; S.AmbientOcclusionIntensity = 0.5f;
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = -0.5f;   // indoors a little less bright overall
	}
	GConfig->GetBool(TEXT("ADP.Boxes"), TEXT("FrameRateOn"), bFpsBox, GGameUserSettingsIni);
	ADPTalkCam::LoadSetting();
	{ bool bFG = false; GConfig->GetBool(TEXT("ADP.Graphics"), TEXT("FrameGeneration"), bFG, GGameUserSettingsIni); SetFrameGen(bFG); }
	ADPAnim::Load();
	// an update that could not be put in place last time is said in Settings > Updates (not passed over in silence)
	{ const FString P = LastUpdateProblem(); if (!P.IsEmpty()) UpdateStatus = TEXT("The last update could not be installed: ") + P.RightChop(15).TrimStart() + TEXT(" Check for updates and install it again (Windows asks for permission)."); }
	// bloom and blur as last chosen (Settings: Off, Low, Medium, High, Epic)
	{ int32 B = 4, M = 4; GConfig->GetInt(TEXT("ADP.Graphics"), TEXT("Bloom"), B, GGameUserSettingsIni); GConfig->GetInt(TEXT("ADP.Graphics"), TEXT("Blur"), M, GGameUserSettingsIni); SetBloom(B); SetBlur(M); }
	PrimaryActorTick.bCanEverTick = true;
	FirstStartScan();

	Plan.Load();
	HoloMap = SNew(SHoloMap);
	HoloMap->SetPlan(Plan);
	HoloMap->SetHeading(AAirfield::Shared().Heading);
	HoloMap->LiveJetways = [this](TArray<FVector4f>& Out) { if (UWorld* Wd = GetWorld()) for (TActorIterator<AJetwayRigs> It(Wd); It; ++It) { It->MapShapes(Out); break; } if (const AGSE* Gs = AGSE::Find(GetWorld())) Gs->MapShapes(Out); };   // (the jetways on the map, live)
	// (the compass strip reads the map's bearing: set up below, once the strip is made)   // (the compass: true directions on the real globe)
	HoloMap->OnOpen = [this]() { ToggleMap(); };
	Settings = MakeSettings();
	MakeWardrobe();
	Perf = MakePerf();
	TopBar = MakeTopBar();
	Settings->SetVisibility(EVisibility::Collapsed);
	CrashPanel = MakeCrashPanel();
	UnstuckPanel = MakeUnstuckPanel();
	LoadingBox = MakeLoading();
	DeviceLegend = MakeDeviceLegend();
	PanelHint = MakePanelHint();
	DeviceLegend->SetVisibility(EVisibility::Collapsed);
	LoadingBox->SetVisibility(EVisibility::Collapsed);
	UnstuckPanel->SetVisibility(EVisibility::Collapsed);
	CrashPanel->SetVisibility(FindNewCrash() ? EVisibility::Visible : EVisibility::Collapsed);
	Breadcrumb(TEXT("Started, the title screen"));
	Perf->SetVisibility(EVisibility::Collapsed);

	GameBox = SNew(SBox);
	GameBox->SetVisibility(EVisibility::Collapsed);

	// the hangars' shortcuts for the full-screen map: one for each hangar on the airfield, outside it facing its doors
	TSharedRef<SVerticalBox> HangarList = SNew(SVerticalBox);
	{
		FAirfieldData Field;
		if (Field.Load())
			for (int32 i = 0; i < Field.Hangars.Num(); ++i)
			{
				const FAirfieldData::FHangarSite& H = Field.Hangars[i];
				HangarAt.Add(FVector2D(H.X, H.Y)); HangarSize.Add(H.Size);
				const FString Label = FString::Printf(TEXT("HANGAR %d (%s): OUTSIDE"), i + 1, *FHangarSpec::Get(H.Size).Name);
				HangarList->AddSlot().AutoHeight().Padding(0, 0, 0, i + 1 == Field.Hangars.Num() ? 10 : 4)[Button(Label, [this, i]() { GoHangar(i); })];
			}
		// the fire station's: outside straight on, outside from the side, inside the apparatus hall by the trucks
		HangarList->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("FIRE STATION: OUTSIDE"), [this]() { GoFireStation(0); })];
		HangarList->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("FIRE STATION: FROM THE SIDE"), [this]() { GoFireStation(1); })];
		HangarList->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Button(TEXT("FIRE STATION: INSIDE, BY THE TRUCKS"), [this]() { GoFireStation(2); })];
		// the town's buildings (owner, 2026-11-15): outside each, 25-30 m off, looking at it
		HangarList->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("TOWN: THE CAR DEALERSHIP"), [this]() { OpenTownPlace(TEXT("dealership")); })];
		HangarList->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Button(TEXT("TOWN: YOUR VILLA"), [this]() { OpenTownPlace(TEXT("villa")); })];
	}

	// the airport's own interface, all of it in one layer: gone as one while a screen of its own is up (the new career's
	// steps, the site question, the loading) - the compass, the sprint meter and the Buttons tab lay over the creator
	// (owner, 2026-11-23)
	// (owner, 2026-11-23, to-do 227: the holographic map lay over the creator; nothing of it before the game is fully in -
	//  a positive rule now: only while you really are in the airport, InAirport())
	TSharedRef<SWidget> HudLayer = SAssignNew(HudBox, SOverlay).Visibility_Lambda([this]() { return InAirport() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		// drone mode's line, bottom centre (only while flying, the map closed; clear of the time and weather bar above,
		// the small map at the left and the Buttons panel at the right): speed, the wheel's step, height
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(16, 16, 16, 44)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.06f, 0.1f, 0.75f)).Padding(FMargin(14, 6))
			.Visibility_Lambda([this]() { return Drone.IsValid() && !bGame ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Ink)
				.Text_Lambda([this]()
				{
					if (!Drone.IsValid()) return FText::GetEmpty();
					const ADroneCam* D = Drone.Get();
					const FString H = D->HeightAbove() < 0.f ? FString(TEXT("-")) : FString::Printf(TEXT("%.0f m"), D->HeightAbove());
					const FString Sp = D->Boosting() ? FString(TEXT("BOOST")) : FString::Printf(TEXT("step %g m/s"), D->StepSpeed());
					return FText::FromString(FString::Printf(TEXT("DRONE   %.0f km/h   %s   height %s"), D->SpeedNow() * 3.6f, *Sp, *H));
				})
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(16)[SNew(SBox).Visibility_Lambda([this]() { return HoldingDevice() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })[TopBar.ToSharedRef()]]
		// the stress walk's note (only while it runs: waiting for the world to load, then its result)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.01f, 0.02f, 0.05f, 0.82f)).Padding(FMargin(28, 18))
			.Visibility_Lambda([]() { return ADPStressWalk::Note().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
				SNew(STextBlock).Justification(ETextJustify::Center).Font(FCoreStyle::GetDefaultFontStyle("Bold", 18)).ColorAndOpacity(FLinearColor(0.55f, 0.95f, 1.f))
				.Text_Lambda([]() { return ADPStressWalk::Note(); })
			]
		]
		// the compass, its own strip right above the small map and flush with it (owner, 2026-11-18)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(16, 0, 0, 16 + 240))
		[
			SNew(SBox).WidthOverride(240).HeightOverride(26)
			.Visibility_Lambda([this]() { return bGame || bInLounge || bViewer || HoldingDevice() || (HoloMap.IsValid() && HoloMap->IsFull()) ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[SAssignNew(Compass, SCompassStrip)]
		]
		// the sprint meter, its own strip right under the small map and flush with it (owner, 2026-11-18): full and blue when
		// rested; going down as you sprint flat out, its colour turning through amber to red as you tire; filling again
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(16, 0, 0, 6))
		[
			SNew(SBox).WidthOverride(240).HeightOverride(10)
			.Visibility_Lambda([this]() { return bGame || bInLounge || bViewer || HoldingDevice() || (HoloMap.IsValid() && HoloMap->IsFull()) ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(FLinearColor(0.02f, 0.10f, 0.20f, 0.82f))]
				+ SOverlay::Slot().Padding(FMargin(3, 2))
				[
					SNew(SBox).HAlign(HAlign_Left)
					.WidthOverride_Lambda([this]() { const AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn()); return FOptionalSize(234.f * (Wk ? Wk->SprintFrac() : 1.f)); })
					[
						SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.ColorAndOpacity_Lambda([this]() {
							const AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn()); const float F = Wk ? Wk->SprintFrac() : 1.f;   // (1 rested .. 0 spent)
							const FLinearColor Blue(0.25f, 0.70f, 1.f), Amber(1.f, 0.72f, 0.2f), Red(1.f, 0.18f, 0.12f);
							return FSlateColor(F > 0.5f ? FMath::Lerp(Amber, Blue, (F - 0.5f) * 2.f) : FMath::Lerp(Red, Amber, F * 2.f)); })
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(16, 16, 16, 16))
		[
			SAssignNew(MiniBox, SBox).WidthOverride(240).HeightOverride(240)
			// (this alone decides: never SetVisibility on it, that replaces the rule for good and the map lay over the menus)
			.Visibility_Lambda([this]() {
				// (owner 11-28: never in the test recordings - the aircraft / views runs)
				static const bool bRec = FParse::Param(FCommandLine::Get(), TEXT("AirplaneTest")) || FParse::Param(FCommandLine::Get(), TEXT("ViewsNoShots"));
				const bool bHold = HoldingDevice(), bAway = bGame || bInLounge || bViewer || bWardrobe || bDevice || bMiniAway || bHold || bRec;
				// one log line whenever the map comes or goes, naming what hid it (owner 11-28: "the holographic map is not there")
				static int32 LastAway = -1;
				if (LastAway != (bAway ? 1 : 0))
				{
					LastAway = bAway ? 1 : 0;
					ADP_LOG(TEXT("Holomap: small map %s (menu %d lounge %d viewer %d wardrobe %d device %d test-away %d holding %d)"), bAway ? TEXT("hidden") : TEXT("shown"),
						bGame ? 1 : 0, bInLounge ? 1 : 0, bViewer ? 1 : 0, bWardrobe ? 1 : 0, bDevice ? 1 : 0, bMiniAway ? 1 : 0, bHold ? 1 : 0);
				}
				return bAway ? EVisibility::Collapsed : EVisibility::Visible; })
			[
				// the map, and beside it (full screen only) its shortcuts in their own column: nothing of the interface lies
				// over the map's drawing (owner, 2026-11-13: no UI in the way of another)
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[HoloMap.ToSharedRef()]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(12, 0, 0, 0)
				[
					SNew(SVerticalBox)
					.Visibility_Lambda([this]() { return HoloMap.IsValid() && HoloMap->IsFull() ? EVisibility::Visible : EVisibility::Collapsed; })
					// drone mode: the map closes and you fly (its own row at the top of the column, nothing over the map)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Button(TEXT("DRONE MODE"), [this]() { EnterDrone(); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("YOUR OFFICE"), [this]() { GoYourOffice(); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("GATE 4 (UPPER FLOOR)"), [this]() { GoGate4(); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("APRON: THE TERMINAL AND JETWAY"), [this]() { GoApron(); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("MAIN ENTRANCE"), [this]() { GoEntrance(); })]
					// the 16 gates (2026-11-17): the tax free, the A380 gate, the baggage claim
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("TAX FREE"), [this]() { GoTaxFree(); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("GATE 13 (A380)"), [this]() { GoGate13(); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Button(TEXT("BAGGAGE CLAIM"), [this]() { GoClaim(); })]
					// the control tower's three
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("TOWER: THE CAB"), [this]() { GoTowerCab(); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Button(TEXT("TOWER: THE BALCONY"), [this]() { GoTowerBalcony(); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Button(TEXT("TOWER: OUTSIDE, AT ITS DOOR"), [this]() { GoTowerFoot(); })]
					// one for each hangar
					+ SVerticalBox::Slot().AutoHeight()[HangarList]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox).Visibility_Lambda([this]() { return HoloMap.IsValid() && HoloMap->HasRoute() ? EVisibility::Visible : EVisibility::Collapsed; })
						[Button(TEXT("CLEAR WAYPOINTS"), [this]() { if (HoloMap.IsValid()) HoloMap->ClearRoute(); })]
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 8, 0, 0)
		[
			// TESTING (for now): the time of day and the weather, at the very top in the middle (free the pointer with the
			// middle mouse button to use it); the announcements' captions sit below it, never on it
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Panel)
			.Padding(FMargin(10, 4))
			.Visibility_Lambda([this]() { return bGame || bHidden || bWardrobe || bWhoAreYou || HoldingDevice() || AtHmi() ? EVisibility::Collapsed : EVisibility::Visible; })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("TEST  ·  TIME")))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(180)
					[
						SNew(SSlider)
						.Value_Lambda([]() { return ASunClock::HourOverride < 0 ? 0.5f : ASunClock::HourOverride / 24.f; })
						.OnValueChanged_Lambda([](float V) { ASunClock::HourOverride = V * 24.f; ASunClock::Refresh(); })
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 6, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(64)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { const float H = ASunClock::HourOverride; return FText::FromString(H < 0 ? FString(TEXT("REAL")) : FString::Printf(TEXT("%02d:%02d"), int32(H) % 24, int32(H * 60) % 60)); })]]
				+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("REAL TIME"), []() { ASunClock::HourOverride = -1.f; ASunClock::Refresh(); })]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)[WeatherButtons()]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(16)[Perf.ToSharedRef()]
		+ SOverlay::Slot()
		[
			// the frame-rate box (Settings): small, draggable with the pointer free (middle mouse)
			SAssignNew(FpsBox, SDragBox).Name(TEXT("FrameRate")).Start(FVector2D(0.86, 0.22))
			.Visibility_Lambda([this]() { return bFpsBox && !bGame && !bHidden && !HoldingDevice() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(Panel)
				.Padding(FMargin(10, 5))
				.Cursor(EMouseCursor::GrabHand)
				[
					SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Ink)
					.Text_Lambda([this]() { const int32 Mul = ADPFrameGen::Enabled() ? ADPFrameGen::Multiplier() : (bFrameGen ? 2 : 1); return FText::FromString(Mul > 1 ? FString::Printf(TEXT("%d FPS with frame generation  ·  %d rendered"), FMath::RoundToInt(FpsSmooth * Mul), FMath::RoundToInt(FpsSmooth)) : FString::Printf(TEXT("%d FPS  ·  %.1f ms"), FMath::RoundToInt(FpsSmooth), 1000.f / FMath::Max(1.f, FpsSmooth))); })
				]
			]
		]
		+ SOverlay::Slot()
		[
			// the 3D viewer's flight: what it is, where from and to, how high and how fast (drag it with the pointer free)
			SNew(SDragBox).Name(TEXT("FlightInfo")).Start(FVector2D(0.02, 0.3))
			.Visibility_Lambda([this]() { return bViewer && !bGame && !bHidden && Viewer && Viewer->HasFlight() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(Panel)
				.Padding(FMargin(14, 10))
				.Cursor(EMouseCursor::GrabHand)
				[
					SNew(SBox).WidthOverride(330)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[SNew(STextBlock).Font(Font(16)).ColorAndOpacity(FLinearColor(1.f, 0.82f, 0.29f)).Text_Lambda([this]() { const FFlightSample& F = Viewer->Now(); return FText::FromString(F.Callsign.IsEmpty() ? F.Id : F.Callsign); })]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([this]() { const FFlightSample& F = Viewer->Now(); return FText::FromString(FString::Printf(TEXT("%s  ·  %s  %s"), *F.Airline, *F.Type, *F.Reg)); })]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[SNew(STextBlock).Font(Font(12)).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([this]() { const FFlightSample& F = Viewer->Now(); return FText::FromString(FString::Printf(TEXT("%s %s  \u2192  %s %s"), *F.From, *F.FromName, *F.To, *F.ToName)); })]
						+ SVerticalBox::Slot().AutoHeight()
						[SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([this]() { const FFlightSample& F = Viewer->Now();
							return FText::FromString(FString::Printf(TEXT("Altitude %s ft   Speed %d kt\nHeading %03d\u00b0   Climb %+d ft/min\n%s%s"), *FText::AsNumber(FMath::RoundToInt(F.AltM / 0.3048 / 10) * 10).ToString(), FMath::RoundToInt(F.Gs), FMath::RoundToInt(F.Hdg) % 360, FMath::RoundToInt(F.Vs),
								*F.Phase, F.PaxMax > 0 ? *FString::Printf(TEXT("   ·   %d / %d passengers"), F.Pax, F.PaxMax) : TEXT(""))); })]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
						[SNew(STextBlock).Font(Font(8)).ColorAndOpacity(FLinearColor(0.6f, 0.68f, 0.78f)).AutoWrapText(true).Text(FText::FromString(TEXT("Mouse: look round   Wheel: closer / further   Middle button: move this box   Esc: back"))) ]
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(48, 0, 0, 0)[WardrobeBox.ToSharedRef()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[UnstuckPanel.ToSharedRef()]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(24, 0, 0, 84))[DeviceLegend.ToSharedRef()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 36))[PanelHint.ToSharedRef()]   // (above a computer's taskbar)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 170))
		[
			// at a work place of a job on an aircraft (GSEMechYou.cpp, hangar step 5): what E / X does there
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.05f, 0.09f, 0.78f)).Padding(FMargin(14, 7))
			.Visibility_Lambda([this]() { return !AGSE::MechPrompt().IsEmpty() && !bGame && HintLeft <= 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).ColorAndOpacity(FLinearColor(0.9f, 0.96f, 1.f)).Text_Lambda([]() { return FText::FromString(AGSE::MechPrompt()); })]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 120))
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.05f, 0.09f, 0.82f)).Padding(FMargin(16, 9))
			.Visibility_Lambda([this]() { return HintLeft > 0.f && !bGame ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13)).ColorAndOpacity(FLinearColor(0.9f, 0.96f, 1.f)).Text_Lambda([this]() { return FText::FromString(HintText); })]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(16)
		[
			// the Buttons panel: the lower right corner is its own, nothing else is ever placed there (in the 3D airport;
			// the menus have their own buttons there, and the controller works them as on the phone)
			SNew(SBorder)
			.Visibility_Lambda([this]() { return bGame ? EVisibility::Collapsed : EVisibility::Visible; })
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Panel)
			.Padding(FMargin(10, 6))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SAssignNew(ButtonsList, SVerticalBox)
					.Visibility_Lambda([this]() { return bButtonsOpen && !bWardrobe ? EVisibility::Visible : EVisibility::Collapsed; })
				]
				// at the wardrobe the legend is the wardrobe's (owner, 2026-11-12), not the walking keys
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SVerticalBox)
					.Visibility_Lambda([this]() { return bButtonsOpen && bWardrobe ? EVisibility::Visible : EVisibility::Collapsed; })
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("YOUR WARDROBE")))]
					+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("Click a category: it opens, and the view goes with it")))]
					+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("   (your face for hats and sunglasses, your feet for shoes)")))]
					+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("Click a piece: you wear it, and it is saved")))]
					+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(ADPInput::CurrentPad() != ADPInput::EPad::None ? TEXT("Pad X, B: close the wardrobe") : TEXT("E, Esc: close the wardrobe")); })]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("The holographic map is back when you close it")))]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
					[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("BUTTONS")))]
					+ SHorizontalBox::Slot().AutoWidth()[SAssignNew(ButtonsHeaderGlyph, SBox)]
				]
			]
		]
		// talking to someone (People.h): the frosted card beside their face (UI/TalkCard.h)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SAssignNew(TalkCard, STalkCard).World(GetWorld())
			.Visibility_Lambda([this]() { AADPPeople* Pp = AADPPeople::Get(GetWorld()); return Pp && Pp->MenuOpen() && !bGame ? EVisibility::Visible : EVisibility::Collapsed; })
		]
		// what's said within your hearing (People.h): who, the line, and how it is said (for the voices later)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 120))
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)).Padding(FMargin(14, 6))
			.Visibility_Lambda([this]() { AADPPeople* Pp = AADPPeople::Get(GetWorld()); return Pp && Pp->SubT > 0.f && !bGame ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(STextBlock).Font(Font(12, "Regular")).ColorAndOpacity(FLinearColor::White).AutoWrapText(true).Justification(ETextJustify::Center)
				.Text_Lambda([this]() { AADPPeople* Pp = AADPPeople::Get(GetWorld()); return FText::FromString(Pp ? FString::Printf(TEXT("%s:  %s   (%s)"), *Pp->SubWho, *Pp->SubLine, AADPPeople::ToneName(Pp->SubTone)) : FString()); })
			]
		]
		// the jetway's control panel menu (E at the console in its cab): its state, Dock, Undock, Close
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Panel).Padding(FMargin(22, 16))
			.Visibility_Lambda([this]() { return bJetMenu && !bGame ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 4)
				[SNew(STextBlock).Font(Font(13)).ColorAndOpacity(Ink).Text_Lambda([this]() { AJetwayRigs* JR = AJetwayRigs::Get(GetWorld()); return FText::FromString(FString::Printf(TEXT("JETWAY %s  ·  CONTROL PANEL"), JR ? *JR->Name(JetMenuJ).RightChop(2) : TEXT("?"))); })]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 12)
				[SNew(STextBlock).Font(Font(10, "Regular")).ColorAndOpacity(Ink).Text_Lambda([this]()
				{
					AJetwayRigs* JR = AJetwayRigs::Get(GetWorld()); if (!JR) return FText::GetEmpty();
					const AJetwayRigs::EState St = JR->State(JetMenuJ);
					FString T = St == AJetwayRigs::EState::Docked ? TEXT("Docked at the aircraft") : St == AJetwayRigs::EState::Parked ? TEXT("At rest") : St == AJetwayRigs::EState::Docking ? TEXT("Driving out to the aircraft...") : TEXT("Pulling back...");
					if (!AJetwayRigs::LastNote.IsEmpty()) T += TEXT("  ·  ") + AJetwayRigs::LastNote;
					return FText::FromString(T);
				})]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)[BigButton(TEXT("DOCK"), [this]() { if (AJetwayRigs* JR = AJetwayRigs::Get(GetWorld())) JR->Dock(JetMenuJ); })]
					+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)[BigButton(TEXT("UNDOCK"), [this]() { if (AJetwayRigs* JR = AJetwayRigs::Get(GetWorld())) JR->Undock(JetMenuJ); })]
					+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)[BigButton(TEXT("CLOSE"), [this]() { CloseJetMenu(); })]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)
				[SNew(STextBlock).Font(Font(8, "Regular")).ColorAndOpacity(FLinearColor(0.6f, 0.68f, 0.78f)).Text(FText::FromString(TEXT("E or Esc: close")))]
			]
		]
		// the jetway button, lower right (owner, 2026-11-16): the nearest jetway out to the aircraft, or back
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 14, 64))
		[
			SNew(SBox).Visibility_Lambda([this]() { return !bGame && !bHidden && !bJetMenu && !HoldingDevice() && NearJetway(4000.f) != INDEX_NONE ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				SNew(SButton).ButtonColorAndOpacity(FLinearColor(0.05f, 0.2f, 0.36f, 0.9f)).ContentPadding(FMargin(10, 4))
				.OnClicked_Lambda([this]()
				{
					AJetwayRigs* JR = AJetwayRigs::Get(GetWorld()); const int32 J = NearJetway(4000.f);
					if (JR && J != INDEX_NONE) JR->Toggle(J);
					return FReply::Handled();
				})
				[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([this]()
				{
					AJetwayRigs* JR = AJetwayRigs::Get(GetWorld()); const int32 J = NearJetway(4000.f);
					if (!JR || J == INDEX_NONE) return FText::GetEmpty();
					const AJetwayRigs::EState St = JR->State(J);
					const FString What = St == AJetwayRigs::EState::Parked ? TEXT("DOCK") : St == AJetwayRigs::EState::Docked ? TEXT("UNDOCK") : TEXT("MOVING...");
					FString T = FString::Printf(TEXT("JETWAY %s  ·  %s"), *JR->Name(J).RightChop(2), *What);
					if (!AJetwayRigs::LastNote.IsEmpty()) T += TEXT("  ·  ") + AJetwayRigs::LastNote;
					return FText::FromString(T);
				})]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 92, 0, 0)
		[
			SAssignNew(CaptionBox, SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Panel)
			.Padding(FMargin(16, 8))
			.Visibility_Lambda([this]() { return CaptionTime > 0 && CallGain() > 0.05f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[SNew(STextBlock).Font(Font(12)).ColorAndOpacity(Ink).Text_Lambda([this]() { return FText::FromString(TEXT("ANNOUNCEMENT  ·  ") + CallText); })]
		];
	Root = SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot()
		[
			// (the character creator's page lies in the middle 16:9 of the screen, the part its stage's camera always shows
			//  whole: on 32:9, 21:9 and 16:10 the names, panels and figures stand as on 16:9, nothing off the screen - 279)
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
			.Visibility_Lambda([this]() { return bWhoAreYou ? EVisibility::Visible : EVisibility::SelfHitTestInvisible; })
			.OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent&) { return bWhoAreYou ? FReply::Handled() : FReply::Unhandled(); })   // (a click beside it keeps the keyboard on the page)
			.Padding_Lambda([this]()
			{
				if (!bWhoAreYou || !Root.IsValid()) return FMargin(0.f);
				const FVector2f S = FVector2f(Root->GetCachedGeometry().GetLocalSize());
				return FMargin(FMath::Max(0.f, (S.X - S.Y * 16.f / 9.f) * 0.5f), FMath::Max(0.f, (S.Y - S.X * 9.f / 16.f) * 0.5f));
			})
			[GameBox.ToSharedRef()]
		]
		+ SOverlay::Slot()[HudLayer]
		// the Maintenance page over the device's screen (to-do 311, UI/MaintPage.cpp)
		+ SOverlay::Slot().Padding(48.f)[SAssignNew(MaintBox, SBox).Visibility_Lambda([this]() { return bMaintPage && bDevice ? EVisibility::Visible : EVisibility::Collapsed; })]
		// the hire cards over the device's screen (owner 12-01, UI/HirePage.cpp)
		+ SOverlay::Slot().Padding(48.f)[SAssignNew(HireBox, SBox).Visibility_Lambda([this]() { return bHirePage && bDevice ? EVisibility::Visible : EVisibility::Collapsed; })]
		// the Vehicles page over the device's screen (to-do 318, UI/VehiclesPage.cpp)
		+ SOverlay::Slot().Padding(48.f)[SAssignNew(VehiclesBox, SBox).Visibility_Lambda([this]() { return bVehiclesPage && bDevice ? EVisibility::Visible : EVisibility::Collapsed; })]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			// the first start's question: the scan's suggestion, taken only if you say yes (a question of the menus: outside the airport's layer)
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Panel)
			.Padding(20)
			.Visibility_Lambda([this]() { return SuggestedQuality >= 0 && !OwnScreen() && !bLoading ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[SNew(STextBlock).Font(Font(13)).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("YOUR PC WAS MEASURED")))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
				[
					SNew(STextBlock).Font(Font(10, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true)
					.Text_Lambda([this]() { const TCHAR* N[] = {TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC"), TEXT("CINEMATIC")};
						return FText::FromString(FString::Printf(TEXT("Suggested graphics quality for this PC: %s.  Use it? Nothing changes unless you say yes; you can change it any time in Settings (Tab)."), N[FMath::Clamp(SuggestedQuality, 0, 4)])); })
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[Button(TEXT("YES, USE IT"), [this]() { AnswerQuality(true); })]
					+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("NO, KEEP MINE"), [this]() { AnswerQuality(false); })]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Settings.ToSharedRef()]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)[LoadingBox.ToSharedRef()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[SNew(SBox).Visibility_Lambda([this]() { return InAirport() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[CrashPanel.ToSharedRef()]];

	if (GEngine && GEngine->GameViewport) GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), 10);
	// from launch until the menus' page is up: black, nothing of the airport (the page then shows the loading screen)
	if (GEngine && GEngine->GameViewport && !FParse::Param(FCommandLine::Get(), TEXT("PhotoTour")))
		GEngine->GameViewport->AddViewportWidgetContent(
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.012f, 0.008f, 0.04f, 1.f))
			// (the Chablais test tours draw the world without waiting for the menus' page: the cover too, so the window shows what
			// the camera sees - owner, 2026-11-20: "I only see a violet screen")
			.Visibility_Lambda([this]() { static const bool bTour = FParse::Param(FCommandLine::Get(), TEXT("UIChablais")); return bMenusReady || bTour ? EVisibility::Collapsed : EVisibility::Visible; }), 50);
	// while the roads and the town are still being built (ADPLateWorld), a note at the top of the 3D view
	if (GEngine && GEngine->GameViewport)
		GEngine->GameViewport->AddViewportWidgetContent(
			SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(0, 70, 0, 0))
			.Visibility_Lambda([this]() { return InAirport() && ADPLateWorld::Started() && !ADPLateWorld::Done() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.03f, 0.09f, 0.82f)).Padding(FMargin(18, 8))
				[
					SNew(STextBlock).Font(Font(11)).ColorAndOpacity(FLinearColor(0.62f, 0.93f, 1.f))
					.Text_Lambda([]() { return FText::FromString(FString::Printf(TEXT("BUILDING THE ROADS AND THE TOWN  ·  %d%%"), FMath::RoundToInt(ADPLateWorld::Progress() * 100.f))); })
				]
			], 11);
	if (FSlateApplication::IsInitialized())
	{
		PadToMenus = MakeShared<FADPPadToMenus>();
		PadToMenus->Hud = this;
		FSlateApplication::Get().RegisterInputPreProcessor(PadToMenus);
	}
	// the game starts on the app's own title screen and main menu (not in photo mode) - opened on the first frame after the
	// airport has loaded, not here: the menus' browser (CEF) starts its helper processes when it is first made, and they
	// must hear back from the game within 60 s; the airport's first frame now takes longer than that in the editor, so
	// made here they timed out and the menus stayed black (2026-11-15)
	bMenusPending = !FParse::Param(FCommandLine::Get(), TEXT("PhotoTour"));

	// the keys: M map, Tab settings, P performance, H hide, Esc or a double-click to show again
	if (APlayerController* PC = GetOwningPlayerController())
	{
		EnableInput(PC);
		// the controls table is checked first: no key or button is ever used twice
		ADPInput::CheckNoConflicts();
		ADPInput::CurrentPad() = ADPInput::DetectPad();
		// (it only watches which device is in use: it never uses up the key, so walking and everything else still get it)
		InputComponent->BindKey(EKeys::AnyKey, IE_Pressed, this, &AADPHUD::OnAnyKey).bConsumeInput = false;
		InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &AADPHUD::ToggleButtons);
		InputComponent->BindKey(EKeys::Gamepad_Special_Left, IE_Pressed, this, &AADPHUD::ToggleButtons);
		InputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AADPHUD::MenusKey);   // (owner 2026-11-18: the Overview only from your tablet and the PCs)
		InputComponent->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &AADPHUD::ToggleTablet).bConsumeInput = false;   // (your tablet; in a truck it stays the high beams)
		InputComponent->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &AADPHUD::ToggleMap);
		InputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &AADPHUD::ToggleHide);
		InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &AADPHUD::ToggleSettings);
		InputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AADPHUD::Interact);
		InputComponent->BindKey(EKeys::G, IE_Pressed, this, &AADPHUD::MenusKey);
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AADPHUD::Interact);
		// the phone in your hand: its side button (the arrow keys, the pad's D-pad), its screen's swipe (the mouse wheel)
		InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &AADPHUD::PhoneSideUp).bConsumeInput = false;
		InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &AADPHUD::PhoneSideDown).bConsumeInput = false;
		InputComponent->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &AADPHUD::PhoneSideUp).bConsumeInput = false;
		InputComponent->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &AADPHUD::PhoneSideDown).bConsumeInput = false;
		InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AADPHUD::PhoneWheelUp).bConsumeInput = false;
		InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AADPHUD::PhoneWheelDown).bConsumeInput = false;
		// (a click on the phone or a screen uses it too; the click still goes on to everything else)
		InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AADPHUD::Interact).bConsumeInput = false;
		InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AADPHUD::ToggleMap);
		InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AADPHUD::ToggleTablet);     // (your tablet, to-do 117)
		InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &AADPHUD::ToggleSettings);  // (Settings moved off Tab)
		InputComponent->BindKey(EKeys::F5, IE_Pressed, this, &AADPHUD::SaveNow);           // (save now: to-do 192)
		InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AADPHUD::TogglePerf);
		InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AADPHUD::HideUI);
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AADPHUD::OnEscape);
		InputComponent->BindKey(EKeys::LeftMouseButton, IE_DoubleClick, this, &AADPHUD::ShowUI);
	}
}

void AADPHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	SavePose();   // (your place, for Continue)
	if (Root.IsValid() && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	if (PadToMenus.IsValid() && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(PadToMenus);
	Super::EndPlay(Reason);
}

void AADPHUD::FirstStartScan()
{
	// the device scan, once: the PC is measured and a quality SUGGESTED (Yes / No); nothing changes unless you say yes
	const FString Flag = FPaths::ProjectSavedDir() / TEXT("DeviceScanned.txt");
	if (FPaths::FileExists(Flag)) return;
	const Scalability::FQualityLevels Q = Scalability::BenchmarkQualityLevels();
	SuggestedQuality = Q.GetSingleQualityLevel();
	if (SuggestedQuality < 0) SuggestedQuality = FMath::Clamp(FMath::Min(Q.ShadowQuality, Q.GlobalIlluminationQuality), 0, 4);
}

void AADPHUD::AnswerQuality(bool bYes)
{
	if (bYes)
		if (UGameUserSettings* S = Prefs()) { S->SetOverallScalabilityLevel(SuggestedQuality); Save(S); }
	SuggestedQuality = -1;
	FFileHelper::SaveStringToFile(bYes ? TEXT("suggestion taken") : TEXT("suggestion declined"), *(FPaths::ProjectSavedDir() / TEXT("DeviceScanned.txt")));
}

#pragma endregion

#pragma region Panels

/** A field-of-view slider: -1 the one for all views, 0..3 a view's own (ADPFov.h). */
TSharedRef<SWidget> AADPHUD::FovSlider(int32 View)
{
	auto Val = [View]() -> float& { ADPFov::Read(); return View < 0 ? ADPFov::All : ADPFov::Each[View]; };
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
		[
			SNew(SSlider)
			.Value_Lambda([Val]() { return (Val() - ADPFov::Min) / (ADPFov::Max - ADPFov::Min); })
			.OnValueChanged_Lambda([Val](float V) { Val() = FMath::RoundToFloat(ADPFov::Min + V * (ADPFov::Max - ADPFov::Min)); })
			.OnMouseCaptureEnd_Lambda([]() { ADPFov::Save(); })
			.OnControllerCaptureEnd_Lambda([]() { ADPFov::Save(); })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
		[SNew(SBox).WidthOverride(56)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([Val]() { return FText::FromString(FString::Printf(TEXT("%.0f\u00B0"), Val())); })]];
}

TSharedRef<SWidget> AADPHUD::MakeTopBar()
{
	TSharedRef<SHorizontalBox> Bar = SNew(SHorizontalBox);
	Bar->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[Button(TEXT("TABLET  (TAB)"), [this]() { ToggleTablet(); })];
	Bar->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[Button(TEXT("MAP  (M)"), [this]() { ToggleMap(); })];
	Bar->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[Button(TEXT("SETTINGS  (F10)"), [this]() { ToggleSettings(); })];
	Bar->AddSlot().AutoWidth()[Button(TEXT("HIDE UI  (H)"), [this]() { HideUI(); })];
	// under the bar: your airline, its money and the time (once a game is running in the menus)
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Bar]
		+ SVerticalBox::Slot().AutoHeight().Padding(2, 6, 0, 0)
		[
			SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Ink)
			.Visibility_Lambda([this]() { return StatusLine.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			.Text_Lambda([this]() { return FText::FromString(StatusLine + TEXT("   ·   ") + ADPSite::LocalNow().ToString(TEXT("%H:%M"))); })
		];
}

TSharedRef<SWidget> AADPHUD::VolumeSlider(int32 I)
{
	// a smooth slider from off to full, kept in the settings file
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
		[
			SNew(SSlider)
			.Value_Lambda([this, I]() { return Vol[I]; })
			.OnValueChanged_Lambda([this, I](float V) { Vol[I] = V; })
			.OnMouseCaptureEnd_Lambda([this, I]() { GConfig->SetFloat(TEXT("ADP.Announcements"), *FString::Printf(TEXT("Volume%d"), I), Vol[I], GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(10, 0, 0, 0).VAlign(VAlign_Center)
		[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([this, I]() { return FText::FromString(Vol[I] < 0.01f ? FString(TEXT("OFF")) : FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Vol[I] * 100))); })];
}

TSharedRef<SWidget> AADPHUD::WeatherButtons()
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 T = 0; T < 8; ++T)
		Row->AddSlot().AutoWidth().Padding(0, 0, 3, 0)
		[
			SNew(SButton)
			.ButtonColorAndOpacity_Lambda([T]() { return ASunClock::Theme == T ? FLinearColor(0.15f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
			.ContentPadding(FMargin(6, 2))
			.OnClicked_Lambda([T]() { ASunClock::HoldTheme(T); GConfig->SetInt(TEXT("ADP.Testing"), TEXT("Weather"), T, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); return FReply::Handled(); })
			[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text(FText::FromString(ASunClock::ThemeName(T)))]
		];
	// (the chosen theme stays until live weather is asked for again, to-do 281)
	Row->AddSlot().AutoWidth().Padding(6, 0, 0, 0)[Button(TEXT("LIVE"), []() { ASunClock::ReleaseTheme(); })];
	return Row;
}

TSharedRef<SWidget> AADPHUD::MakeSettings()
{
	for (int32 I = 0; I < 4; ++I) GConfig->GetFloat(TEXT("ADP.Announcements"), *FString::Printf(TEXT("Volume%d"), I), Vol[I], GGameUserSettingsIni);
	TSharedRef<SHorizontalBox> Quality = SNew(SHorizontalBox);
	const TCHAR* Names[] = {TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC"), TEXT("CINEMATIC")};
	for (int32 q = 0; q < 5; ++q)
		Quality->AddSlot().AutoWidth().Padding(0, 0, 4, 0)[ChoiceButton(Names[q], [q]() { if (UGameUserSettings* S = Prefs()) { S->SetOverallScalabilityLevel(q); Save(S); } },
			[q]() { const UGameUserSettings* S = Prefs(); return S && S->GetOverallScalabilityLevel() == q; })];
	TSharedRef<SHorizontalBox> Limit = SNew(SHorizontalBox);
	for (const float L : {30.f, 60.f, 120.f, 0.f})
		Limit->AddSlot().AutoWidth().Padding(0, 0, 4, 0)[ChoiceButton(L > 0 ? FString::Printf(TEXT("%d FPS"), int32(L)) : TEXT("NO LIMIT"), [L]() { if (UGameUserSettings* S = Prefs()) { S->SetFrameRateLimit(L); Save(S); } },
			[L]() { const UGameUserSettings* S = Prefs(); return S && FMath::IsNearlyEqual(S->GetFrameRateLimit(), L, 0.5f); })];

	GNeonUI = true;   // (the options inside are drawn in the neon look: Button() and Caption() look at it)
	GNeonLastHead.Reset(); GNeonNoDividers = false;
	TSharedRef<SVerticalBox> CatGraphics = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Graphics quality"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 10)[Quality]
			+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Ink).Text_Lambda([]()
			{
				const UGameUserSettings* S = Prefs();
				return FText::FromString(FString::Printf(TEXT("Render scale: %d%%  (sharpened back up to full size by TSR)"), S ? FMath::RoundToInt(S->GetResolutionScaleNormalized() * 50 + 50) : 100));
			})]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 10)
			[
				SNew(SSlider)
				.Value_Lambda([]() { const UGameUserSettings* S = Prefs(); return S ? S->GetResolutionScaleNormalized() : 1.f; })
				.OnValueChanged_Lambda([](float V) { if (UGameUserSettings* S = Prefs()) { S->SetResolutionScaleNormalized(V); S->ApplySettings(false); } })
				.OnMouseCaptureEnd_Lambda([]() { Save(Prefs()); })
			]
			// bloom (the glow round bright lights) and blur (motion blur and the soft background of depth of field):
			// Off, Low, Medium, High, Epic; the one in use lit
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Bloom (the glow round bright lights)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)[LevelRow(true)]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Blur (motion blur and depth of field)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)[LevelRow(false)]
			// the camera that goes in on the one you talk to
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Talk camera (close up on the one you talk to)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10).HAlign(HAlign_Left)
			[
				SNew(SButton)
				.ButtonColorAndOpacity_Lambda([]() { return ADPTalkCam::IsOn() ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
				.ContentPadding(FMargin(10, 4))
				.OnClicked_Lambda([]() { ADPTalkCam::SetOn(!ADPTalkCam::IsOn()); return FReply::Handled(); })
				[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(ADPTalkCam::IsOn() ? TEXT("ON") : TEXT("OFF")); })]
			]
			// the grass: on or off, and how far the dense near blades reach (the airfield's far tufts are always there)
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Grass (how far the dense blades reach)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
				[
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([]() { return AGrassField::bOn ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([]() { AGrassField::bOn = !AGrassField::bOn; GConfig->SetBool(TEXT("ADP.Graphics"), TEXT("Grass"), AGrassField::bOn, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); return FReply::Handled(); })
					[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(AGrassField::bOn ? TEXT("ON") : TEXT("OFF")); })]
				]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { return AGrassField::NearDistance / 150.f; })
					.OnValueChanged_Lambda([](float V) { AGrassField::NearDistance = FMath::RoundToFloat(V * 150.f); })
					.OnMouseCaptureEnd_Lambda([]() { GConfig->SetFloat(TEXT("ADP.Graphics"), TEXT("GrassNear"), AGrassField::NearDistance, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(56)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(FString::Printf(TEXT("%.0f m"), AGrassField::NearDistance)); })]]
			]
			// (the distant landscape's sharpness slider removed, owner 2026-11-14: the roads out on the land are laid for
			// the terrain at Normal - AGlobe::LandError is fixed)
			// the field of view (owner, 2026-11-18): one slider for every view - walking or driving, first person or from
			// behind - or, with "separate for each view" on, a slider for each (ADPFov.h); degrees as on a 16:9 screen
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Field of view (all views)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)[FovSlider(-1)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([]() { ADPFov::Read(); return ADPFov::bSplit ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([]() { ADPFov::Read(); ADPFov::bSplit = !ADPFov::bSplit; ADPFov::Save(); return FReply::Handled(); })
					[SNew(SBox).WidthOverride(28)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(ADPFov::bSplit ? TEXT("ON") : TEXT("OFF")); })]]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("Separate field of view for each view")))]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(12, 0, 0, 10)
			[
				SNew(SVerticalBox).Visibility_Lambda([]() { return ADPFov::bSplit ? EVisibility::Visible : EVisibility::Collapsed; })
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(ADPFov::Name[0]))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)[FovSlider(0)]
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(ADPFov::Name[1]))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)[FovSlider(1)]
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(ADPFov::Name[2]))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)[FovSlider(2)]
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(ADPFov::Name[3]))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)[FovSlider(3)]
			]
			// the light masts' beams: how far the evening haze they show in reaches (weaker cards: shorter)
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Light beams (how far the masts' beams show in the haze)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { return (ALightMasts::BeamDistance - 60.f) / 440.f; })
					.OnValueChanged_Lambda([](float V) { ALightMasts::BeamDistance = FMath::RoundToFloat(60.f + V * 440.f); ALightMasts::Refresh(); })
					.OnMouseCaptureEnd_Lambda([]() { GConfig->SetFloat(TEXT("ADP.Graphics"), TEXT("BeamDistance"), ALightMasts::BeamDistance, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(56)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(FString::Printf(TEXT("%.0f m"), ALightMasts::BeamDistance)); })]]
			]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Frame limit"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 10)[Limit]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6))   // (wraps onto a second line, never past the panel)
				+ SWrapBox::Slot()[Button(TEXT("VSYNC ON / OFF"), []() { if (UGameUserSettings* S = Prefs()) { S->SetVSyncEnabled(!S->IsVSyncEnabled()); Save(S); } })]
				+ SWrapBox::Slot()[Button(TEXT("PERFORMANCE  (P)"), [this]() { TogglePerf(); })]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.ButtonColorAndOpacity(FLinearColor(0.05f, 0.2f, 0.36f, 0.9f))
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([this]() { SetFrameGen(!bFrameGen); return FReply::Handled(); })
					[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([this]() { return FText::FromString(!bFrameGen ? TEXT("FRAME GENERATION (AMD FSR): OFF") : ADPFrameGen::Installed() ? TEXT("FRAME GENERATION (AMD FSR): ON AT NEXT START") : TEXT("FRAME GENERATION (AMD FSR): ON")); })]
				]
				+ SWrapBox::Slot()
				[
					// the game's own frame generation (made for NVIDIA cards first): on and off live (to-do 111) - at the next start
					// only after a start with AMD's chosen
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([]() { bool b = false; GConfig->GetBool(TEXT("ADP.Graphics"), TEXT("OwnFrameGen"), b, GGameUserSettingsIni); return b ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([this]() { bool b = false; GConfig->GetBool(TEXT("ADP.Graphics"), TEXT("OwnFrameGen"), b, GGameUserSettingsIni); SetOwnFrameGen(!b); return FReply::Handled(); })
					[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { bool b = false; GConfig->GetBool(TEXT("ADP.Graphics"), TEXT("OwnFrameGen"), b, GGameUserSettingsIni);
						return FText::FromString(ADPFrameGen::Installed() ? (ADPFrameGen::Enabled() ? TEXT("OUR FRAME GENERATION: ON") : TEXT("OUR FRAME GENERATION: OFF")) : (b ? TEXT("OUR FRAME GENERATION: ON AT NEXT START") : TEXT("OUR FRAME GENERATION: OFF"))); })]
				]
				+ SWrapBox::Slot()
				[
					// the speed of the cursors on the screens in the game (to-do 263): 100 % is the PC's own pointer
					SNew(SButton)
					.ButtonColorAndOpacity(FLinearColor(0.05f, 0.2f, 0.36f, 0.9f))
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([]() { const float S = ADPGameCursor::Speed(); ADPGameCursor::SetSpeed(S < 0.6f ? 0.75f : S < 0.9f ? 1.f : S < 1.1f ? 1.25f : S < 1.4f ? 1.5f : S < 1.7f ? 2.f : S < 2.5f ? 3.f : 0.5f); return FReply::Handled(); })
					[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(FString::Printf(TEXT("CURSOR SPEED ON SCREENS: %d %%"), FMath::RoundToInt(ADPGameCursor::Speed() * 100.f))); })]
				]
				+ SWrapBox::Slot()
				[
					// the airport's ground (to-do 40f): Low, Medium, High, Ultra in turn - at once
					SNew(SButton)
					.ButtonColorAndOpacity(FLinearColor(0.05f, 0.2f, 0.36f, 0.9f))
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([this]() { ADPGroundQuality::Set((ADPGroundQuality::Level() + 1) % 4, GetWorld()); return FReply::Handled(); })
					[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(FString(TEXT("AIRPORT GROUND: ")) + ADPGroundQuality::Name(ADPGroundQuality::Level())); })]
				]
				+ SWrapBox::Slot()[Button(TEXT("FRAME-RATE BOX"), [this]() { bFpsBox = !bFpsBox; GConfig->SetBool(TEXT("ADP.Boxes"), TEXT("FrameRateOn"), bFpsBox, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); })]
				+ SWrapBox::Slot()[Button(TEXT("SCAN MY PC"), []() { if (UGameUserSettings* S = Prefs()) { S->RunHardwareBenchmark(); S->ApplyHardwareBenchmarkResults(); Save(S); } })]
				+ SWrapBox::Slot()[Button(TEXT("PROBLEM LOG"), []() { FPlatformProcess::ExploreFolder(*(FPaths::ProjectLogDir() / TEXT("Problems.log"))); })]
			];
	// Effects (owner, 2026-11-17: an on/off switch for every effect, and a quality slider where it allows one - Effects.h)
	CatGraphics->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[Caption(TEXT("Effects (each on or off; the slider sets its quality)"))];
	for (int32 E = 0; E < ADPEffects::Count; ++E)
	{
		const ADPEffects::FInfo& I = ADPEffects::Info(E);
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		if (I.bHasSwitch)
			Row->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
			[
				SNew(SButton)
				.ButtonColorAndOpacity_Lambda([E]() { return ADPEffects::On(E) ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
				.ContentPadding(FMargin(10, 4))
				.OnClicked_Lambda([this, E]() { ADPEffects::Set(E, !ADPEffects::On(E), ADPEffects::Quality(E), GetWorld()); return FReply::Handled(); })
				[SNew(SBox).WidthOverride(28)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([E]() { return FText::FromString(ADPEffects::On(E) ? TEXT("ON") : TEXT("OFF")); })]]
			];
		if (I.bHasSlider)
		{
			Row->AddSlot().FillWidth(1).VAlign(VAlign_Center)
			[
				SNew(SSlider)
				.IsEnabled_Lambda([E]() { return ADPEffects::On(E); })
				.Value_Lambda([E]() { return ADPEffects::Quality(E); })
				.OnValueChanged_Lambda([this, E](float V) { ADPEffects::Set(E, ADPEffects::On(E), V, GetWorld()); })
			];
			Row->AddSlot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
			[SNew(SBox).WidthOverride(64)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([E]() { return FText::FromString(ADPEffects::QualityText(E)); })]];
		}
		CatGraphics->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(I.Title))];
		CatGraphics->AddSlot().AutoHeight().Padding(0, 2, 0, 4)[Row];
	}
	// Animations (owner, 2026-11-17, to-do 98): the small extras only; the main animations are never switchable
	CatGraphics->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[Caption(TEXT("Animations (small extras; the main ones always play)"))];
	{
		auto AnimRow = [&](const TCHAR* Title, bool* Flag)
		{
			CatGraphics->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(Title))];
			CatGraphics->AddSlot().AutoHeight().Padding(0, 2, 0, 4)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([Flag]() { return *Flag ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([Flag]() { *Flag = !*Flag; ADPAnim::Save(); return FReply::Handled(); })
					[SNew(SBox).WidthOverride(28)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([Flag]() { return FText::FromString(*Flag ? TEXT("ON") : TEXT("OFF")); })]]
				]
			];
		};
		AnimRow(TEXT("Jetway air hoses sway a little"), &ADPAnim::HoseSway);
		AnimRow(TEXT("Baggage belt strip curtains swing as bags pass"), &ADPAnim::BeltFlaps);
	}
	GNeonLastHead.Reset(); GNeonNoDividers = true;
	TSharedRef<SVerticalBox> CatSound = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Announcements: all"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 6)[VolumeSlider(0)]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Flight calls (boarding, final call, gate closed, delays)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 6)[VolumeSlider(1)]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Passenger calls (passengers asked to the gate or the information desk)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 6)[VolumeSlider(2)]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Information (notices for everyone)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)[VolumeSlider(3)]   // (owner 2026-12-01: every voice is Chatterbox - no engine choice)
			// the voice cache (owner 12-01): its size cap, what is in use, the drive's free space, its folder, and why it is there
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Voice cache"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 2)
			[
				SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 4))
				+ SWrapBox::Slot()[Button(TEXT("1 GB"), []() { ADPChatterbox::SetCacheCapMB(1024); })]
				+ SWrapBox::Slot()[Button(TEXT("2 GB"), []() { ADPChatterbox::SetCacheCapMB(2048); })]
				+ SWrapBox::Slot()[Button(TEXT("5 GB"), []() { ADPChatterbox::SetCacheCapMB(5120); })]
				+ SWrapBox::Slot()[Button(TEXT("10 GB"), []() { ADPChatterbox::SetCacheCapMB(10240); })]
				+ SWrapBox::Slot()[Button(TEXT("20 GB"), []() { ADPChatterbox::SetCacheCapMB(20480); })]
				+ SWrapBox::Slot()[Button(TEXT("50 GB"), []() { ADPChatterbox::SetCacheCapMB(51200); })]
				+ SWrapBox::Slot()[Button(TEXT("CLEAR CACHE"), []() { ADPChatterbox::ClearCache(); GVoiceCacheMsg = TEXT("Cache cleared."); })]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 2)[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([]()
			{
				return FText::FromString(FString::Printf(TEXT("Used: %s of %s    Free on this drive: %s"), *GbText(ADPChatterbox::CacheUsedBytes()),
					*GbText(int64(ADPChatterbox::CacheCapMB()) * 1048576), *GbText(ADPChatterbox::CacheFreeBytes())));
			})]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 2)[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([]()
			{
				return FText::FromString(TEXT("Cache location: ") + ADPChatterbox::CacheFolder());
			})]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 2)
			[
				SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 4))
				+ SWrapBox::Slot()[Button(TEXT("BROWSE..."), []()
				{
					FString Dir;
					if (PickFolder(ADPChatterbox::CacheFolder(), Dir)) MoveVoiceCache(Dir, true);
				})]
				+ SWrapBox::Slot()[Button(TEXT("DEFAULT"), []() { MoveVoiceCache(FString(), true); })]
				+ SWrapBox::Slot()
				[
					SNew(SBox).Visibility_Lambda([]() { return GVoiceCachePending.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
					[Button(TEXT("START EMPTY THERE"), []() { MoveVoiceCache(GVoiceCachePending, false); })]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true)
				.Visibility_Lambda([]() { return GVoiceCacheMsg.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
				.Text_Lambda([]() { return FText::FromString(GVoiceCacheMsg); })]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text(FText::FromString(TEXT(
				"Voice cache: lines spoken by characters that aren't in the game's built-in voice library (for example a passenger's name "
				"or a specific delay) are made on your PC the first time they are needed and stored here, so the next time they play "
				"instantly. When the cache is full, the lines played least recently are deleted. A smaller cache saves disk space; a "
				"larger one means fewer lines need to be made again. One-off lines are cleared when you quit.")))];
	GNeonLastHead.Reset(); GNeonNoDividers = false;
	TSharedRef<SVerticalBox> CatWorld = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Satellite pictures on the globe (free sources, the whole Earth)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 2)
			[
				SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 4))
				+ SWrapBox::Slot()[Button(TEXT("EOX SENTINEL-2 (10 M)"), []() { AGlobe::UseSource(0); })]
				+ SWrapBox::Slot()[Button(TEXT("NASA LANDSAT (30 M)"), []() { AGlobe::UseSource(1); })]
				+ SWrapBox::Slot()[Button(TEXT("NASA BLUE MARBLE (500 M)"), []() { AGlobe::UseSource(2); })]
				+ SWrapBox::Slot()[Button(TEXT("LAND COVER, OFFLINE (ESA)"), []() { AGlobe::UseSource(3); })]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([]() { return FText::FromString(AGlobe::Note); })]
			// the time of year (owner, 2026-11-12): a month and a day, or the real date; the sun's height, the day's
			// length and the sunrise and sunset follow it at once (worked out for this year, so it shifts a little
			// from year to year as in life); and the real-world weather switch (its feed comes later)
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Time of year (the sun's height and the day's length follow it)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)[SNew(SBox).WidthOverride(44)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("Month")))]]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { return (FMath::Max(ASunClock::Month, 1) - 1) / 11.f; })
					.OnValueChanged_Lambda([](float V) { ASunClock::SetDate(1 + FMath::RoundToInt(V * 11.f), FMath::Max(ASunClock::Day, 1)); })
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 6, 0)[SNew(SBox).WidthOverride(28)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text(FText::FromString(TEXT("Day")))]]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { return (FMath::Max(ASunClock::Day, 1) - 1) / 30.f; })
					.OnValueChanged_Lambda([](float V) { ASunClock::SetDate(FMath::Max(ASunClock::Month, 1), 1 + FMath::RoundToInt(V * 30.f)); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 6, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(96)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(ASunClock::DateName()); })]]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Button(TEXT("REAL DATE"), []() { ASunClock::SetDate(0, 0); })]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
				[
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([]() { return ASunClock::bRealWeather ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([]() { ASunClock::SetRealWeather(!ASunClock::bRealWeather); return FReply::Handled(); })
					[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { return FText::FromString(ASunClock::bRealWeather ? TEXT("ON") : TEXT("OFF")); })]
				]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text(FText::FromString(TEXT("Real-world weather at the airport (the live weather feed is coming; until then the weather buttons set it)")))]
			]
			// walk anywhere on Earth: a named place or a latitude and longitude; back to the airport
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Walk anywhere on Earth"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)
			[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([]() { return FText::FromString(AWalkAnywhere::Status() + TEXT("  Pick a place, or type a latitude and longitude (e.g. 62.01, -6.77) and press Enter.")); })]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)
			[
				SNew(SEditableTextBox).Font(Font(10, "Regular")).HintText(FText::FromString(TEXT("Latitude, longitude  or a place's name")))
				.OnTextCommitted_Lambda([this](const FText& T, ETextCommit::Type C) { if (C == ETextCommit::OnEnter) { if (AWalkAnywhere::GoText(GetWorld(), T.ToString())) { if (bSettings) ToggleSettings(); } } })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)
			[
				WalkPlaces()
			]
			// the world's terrain: downloaded once (about 6.6 GB) and kept up to date pack by pack
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("The world's terrain (mountains and valleys everywhere)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)
			[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([]() { return FText::FromString(ADPTerrain::Status()); })]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)
			[
				SNew(SBox).Visibility_Lambda([]() { return ADPTerrain::Fraction() >= 0.f ? EVisibility::Visible : EVisibility::Collapsed; })
				[
					SNew(SProgressText).Height(22.f)
					.Fraction_Lambda([]() { return ADPTerrain::Fraction(); })
					.Extra_Lambda([]() { const double S = ADPTerrain::Speed(); return S > 0 ? FString::Printf(TEXT("%.1f MB/s"), S / 1048576.0) : FString(); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)
			[
				SNew(SBox).Visibility_Lambda([]() { return ADPTerrain::Busy() ? EVisibility::Collapsed : EVisibility::Visible; })
				[
					SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6))
					+ SWrapBox::Slot()[Button(TEXT("DOWNLOAD / UPDATE THE WORLD'S TERRAIN"), []() { ADPTerrain::Start(); })]
					+ SWrapBox::Slot()[Button(TEXT("MOVE IT TO ANOTHER FOLDER"), []() { ADPTerrain::ChooseAndMove(); })]
				]
			]
			// the puddles (owner, 2026-11-13): a Rainy day switch to see them wet (it wets over about a minute, then dries
			// slowly), the wetness now, and their tuning - saved to Content/Settings/Puddles.ini when a slider is let go
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Puddles and wet ground (Rainy day, how wet now, and their look)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
				[
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([]() { APuddles* P = APuddles::Get(); return P && P->IsRainyDay() ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
					.ContentPadding(FMargin(10, 4))
					.OnClicked_Lambda([]() { if (APuddles* P = APuddles::Get()) P->SetRainyDay(!P->IsRainyDay()); return FReply::Handled(); })
					[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { APuddles* P = APuddles::Get(); return FText::FromString(P && P->IsRainyDay() ? TEXT("RAINY DAY: ON") : TEXT("RAINY DAY: OFF")); })]
				]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { APuddles* P = APuddles::Get(); return P ? P->GetWetness() : 0.f; })
					.OnValueChanged_Lambda([](float V) { if (APuddles* P = APuddles::Get()) P->SetWetness(V); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(72)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { APuddles* P = APuddles::Get(); return FText::FromString(P ? FString::Printf(TEXT("wet %.0f%%"), P->GetWetness() * 100.f) : TEXT("-")); })]]
			]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Puddles: how many"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { APuddles* P = APuddles::Get(); return P ? FMath::Clamp((P->GetTuning(TEXT("Amount")) - 0.f) / (1.f - 0.f), 0.f, 1.f) : 0.f; })
					.OnValueChanged_Lambda([](float V) { if (APuddles* P = APuddles::Get()) P->SetTuning(TEXT("Amount"), 0.f + V * (1.f - 0.f)); })
					.OnMouseCaptureEnd_Lambda([]() { if (APuddles* P = APuddles::Get()) P->Save(); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(72)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { APuddles* P = APuddles::Get(); return FText::FromString(P ? FString::Printf(TEXT("%.2f"), P->GetTuning(TEXT("Amount"))) : TEXT("-")); })]]
			]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Puddles: their size (metres)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { APuddles* P = APuddles::Get(); return P ? FMath::Clamp((P->GetTuning(TEXT("Size")) - 0.5f) / (12.f - 0.5f), 0.f, 1.f) : 0.f; })
					.OnValueChanged_Lambda([](float V) { if (APuddles* P = APuddles::Get()) P->SetTuning(TEXT("Size"), 0.5f + V * (12.f - 0.5f)); })
					.OnMouseCaptureEnd_Lambda([]() { if (APuddles* P = APuddles::Get()) P->Save(); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(72)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { APuddles* P = APuddles::Get(); return FText::FromString(P ? FString::Printf(TEXT("%.1f m"), P->GetTuning(TEXT("Size"))) : TEXT("-")); })]]
			]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Puddles: how mirror-like the water is"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { APuddles* P = APuddles::Get(); return P ? FMath::Clamp((P->GetTuning(TEXT("Shine")) - 0.f) / (1.f - 0.f), 0.f, 1.f) : 0.f; })
					.OnValueChanged_Lambda([](float V) { if (APuddles* P = APuddles::Get()) P->SetTuning(TEXT("Shine"), 0.f + V * (1.f - 0.f)); })
					.OnMouseCaptureEnd_Lambda([]() { if (APuddles* P = APuddles::Get()) P->Save(); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(72)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { APuddles* P = APuddles::Get(); return FText::FromString(P ? FString::Printf(TEXT("%.2f"), P->GetTuning(TEXT("Shine"))) : TEXT("-")); })]]
			]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Puddles: rain ripples"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { APuddles* P = APuddles::Get(); return P ? FMath::Clamp((P->GetTuning(TEXT("Ripples")) - 0.f) / (2.f - 0.f), 0.f, 1.f) : 0.f; })
					.OnValueChanged_Lambda([](float V) { if (APuddles* P = APuddles::Get()) P->SetTuning(TEXT("Ripples"), 0.f + V * (2.f - 0.f)); })
					.OnMouseCaptureEnd_Lambda([]() { if (APuddles* P = APuddles::Get()) P->Save(); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(72)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { APuddles* P = APuddles::Get(); return FText::FromString(P ? FString::Printf(TEXT("%.2f"), P->GetTuning(TEXT("Ripples"))) : TEXT("-")); })]]
			]
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Puddles: drying time after rain (hours)"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([]() { APuddles* P = APuddles::Get(); return P ? FMath::Clamp((P->GetTuning(TEXT("DryingHours")) - 0.05f) / (24.f - 0.05f), 0.f, 1.f) : 0.f; })
					.OnValueChanged_Lambda([](float V) { if (APuddles* P = APuddles::Get()) P->SetTuning(TEXT("DryingHours"), 0.05f + V * (24.f - 0.05f)); })
					.OnMouseCaptureEnd_Lambda([]() { if (APuddles* P = APuddles::Get()) P->Save(); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(72)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text_Lambda([]() { APuddles* P = APuddles::Get(); return FText::FromString(P ? FString::Printf(TEXT("%.1f h"), P->GetTuning(TEXT("DryingHours"))) : TEXT("-")); })]]
			];
	GNeonLastHead.Reset(); GNeonNoDividers = false;
	TSharedRef<SVerticalBox> CatControls = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 4)[Caption(TEXT("Controls (keyboard, and the gamepad in use)"))]
			+ SVerticalBox::Slot().AutoHeight()[SAssignNew(SettingsControls, SVerticalBox)];
	GNeonLastHead.Reset(); GNeonNoDividers = false;
	TSharedRef<SVerticalBox> CatUpdates = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Updates"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 2)
			[
				SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true)
				.Text_Lambda([this]() { return FText::FromString(UpdateStatus.IsEmpty() ? FString::Printf(TEXT("This is version %s."), *UpdaterVersion()) : UpdateStatus); })
			]
			// the download's bar, its percentage in the middle and the speed beside it (while downloading)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 4)
			[
				SNew(SBox).Visibility_Lambda([this]() { return UpdateFrac >= 0.f && UpdateBusy ? EVisibility::Visible : EVisibility::Collapsed; })
				[
					SNew(SProgressText).Height(22.f)
					.Fraction_Lambda([this]() { return UpdateFrac; })
					.Extra_Lambda([this]() { return UpdateSpeed > 0 ? FString::Printf(TEXT("%.1f MB/s"), UpdateSpeed / 1048576.0) : FString(); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)[Button(TEXT("CHECK FOR UPDATES"), [this]() { CheckForUpdates(); })]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).Visibility_Lambda([this]() { return (UpdateChain.Num() || !UpdateFullUrl.IsEmpty()) && !UpdateBusy ? EVisibility::Visible : EVisibility::Collapsed; })
					[Button(TEXT("INSTALL UPDATE"), [this]() { InstallUpdate(); })]
				]
			];
	GNeonUI = false;
	return MakeSettingsFrame(CatGraphics, CatSound, CatWorld, CatControls, CatUpdates);
}

TSharedRef<SWidget> AADPHUD::MakePerf()
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(Panel)
		.Padding(10)
		[
			SNew(STextBlock).Font(Font(10, "Mono")).ColorAndOpacity(Ink).Text_Lambda([this]()
			{
				return FText::FromString(FString::Printf(TEXT("%3.0f FPS\nGame   %5.1f ms\nRender %5.1f ms\nGPU    %5.1f ms"),
					FpsSmooth, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())));
			})
		];
}

#pragma endregion

#pragma region Showing and hiding

void AADPHUD::UpdateMouse()
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC) return;
	const bool bHold = HoldingDevice() && !bDevice;
	const bool bPhoneHand = bPhoneHeld && !bGame;   // (the phone in your hand: the mouse is the "+" or the view - never the OS pointer)   // (holding the phone or the tablet: the pointer free to reach the Buttons legend - owner, 2026-11-18)
	const bool bFree = bGame || bDevice || bSettings || bWardrobe || bWhoAreYou || bPointer || bJetMenu || bPeopleMenuWas || bHold || (HoloMap.IsValid() && HoloMap->IsFull());
	// (Unreal counts these calls: cleared first, so the view is never left locked by an earlier one)
	PC->ResetIgnoreLookInput();
	if ((bPointer || bHold) && !bGame) PC->SetIgnoreLookInput(true);
	// the phone or a computer up (or the phone on its way): you stay where you are, looking at it
	PC->ResetIgnoreMoveInput();
	if ((bDevice || bHmiPointer || HmiJ != INDEX_NONE || PhoneDir != 0 || bWardrobe || bWhoAreYou) && !bGame) { PC->SetIgnoreLookInput(true); PC->SetIgnoreMoveInput(true); }
	if (bPhoneHand)
	{
		PC->ResetIgnoreLookInput(); PC->ResetIgnoreMoveInput(); PC->SetIgnoreMoveInput(true);
		if (!bPhoneLook) PC->SetIgnoreLookInput(true);
		PC->bShowMouseCursor = false; PC->SetInputMode(FInputModeGameOnly());
		if (FSlateApplication::IsInitialized()) FSlateApplication::Get().SetAllUserFocusToGameViewport();
		return;
	}
	PC->bShowMouseCursor = bFree;
	if (bFree) { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); PC->SetInputMode(M); }
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
		// the keyboard back to the game (not left on the hidden menus page), so walking works at once
		if (FSlateApplication::IsInitialized()) FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

void AADPHUD::ToggleMap()
{
	if (!HoloMap.IsValid() || bHidden || bInLounge) return;
	const bool bFull = !HoloMap->IsFull();
	if (bFull && !InAirport()) return;   // (no map before the game is in, nor over the menus)
	HoloMap->SetFull(bFull);
	// full screen: the map fills most of the window; small: back in its corner
	StaticCastSharedPtr<SBox>(MiniBox)->SetWidthOverride(bFull ? FOptionalSize(1450) : FOptionalSize(240));   // (the map 1200 wide, its shortcut column beside it)
	StaticCastSharedPtr<SBox>(MiniBox)->SetHeightOverride(bFull ? FOptionalSize(720) : FOptionalSize(240));
	UpdateMouse();
}

void AADPHUD::OpenViewer()
{
	Breadcrumb(TEXT("In the 3D viewer (Unreal)"));
	if (bGame) ToggleGame();
	if (bInLounge) ShowTerminal();
	if (!Viewer)
	{
		FActorSpawnParameters S;
		S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Viewer = GetWorld()->SpawnActor<AFlightViewer>(FVector::ZeroVector, FRotator::ZeroRotator, S);
	}
	if (!Viewer) return;
	Viewer->Open();
	bViewer = true;
	// the walking bar and the map belong to the airport: away while you watch the flight
	if (TopBar.IsValid()) TopBar->SetVisibility(EVisibility::Collapsed);
	UpdateMouse();
}

void AADPHUD::CloseViewer()
{
	if (!bViewer) return;
	bViewer = false;
	if (Viewer) Viewer->Close();
	if (TopBar.IsValid()) TopBar->SetVisibility(bGame ? EVisibility::Collapsed : EVisibility::Visible);
	// the menus stop sending the flight
	if (Browser.IsValid()) Browser->ExecuteJavascript(TEXT("window.__ueViewerClosed && window.__ueViewerClosed()"));
}

void AADPHUD::OnViewerFlight(const FString& Json)
{
	if (bViewer && Viewer) Viewer->OnSample(Json);
}

void AADPHUD::ToggleGame()
{
	if (bHidden) return;
	if (!bGame && Drone.IsValid()) LeaveDrone();   // (the menus from the drone: you're back on your feet first)
	// from the 3D viewer to the menus: the viewer closes, the airport comes back behind them
	if (!bGame && bViewer) CloseViewer();
	bGame = !bGame;
	bPointer = false;
	// out of the menus into the 3D world: its late part (roads, town, land) starts building now (ADPLateWorld)
	if (!bGame) ADPLateWorld::Go();
	if (bGame) Breadcrumb(TEXT("In the menus (the airline game)"));
	// made the first time it is opened, then kept (the game keeps running behind the terminal)
	if (bGame && !bGameMade)
	{
		Bridge = NewObject<UADPBridge>(this);
		Bridge->Hud = this;
		StaticCastSharedPtr<SBox>(GameBox)->SetContent(ADPGameView::Make(Bridge, &Browser));
		bGameMade = true;
	}
	// back to the menus: the title screen again, or the game where you left it
	else if (bGame && Browser.IsValid()) Browser->ExecuteJavascript(TEXT("window.__ueMenus && window.__ueMenus()"));
	// the controller is the menus' only while they are in front
	if (PadToMenus.IsValid()) PadToMenus->Clear();
	GameBox->SetVisibility(bGame ? EVisibility::Visible : EVisibility::Collapsed);
	// the walking interface (the bar, the map) hides while the menus are open: nothing ever overlaps
	TopBar->SetVisibility(bGame ? EVisibility::Collapsed : EVisibility::Visible);
	UpdateMouse();
}

TSharedRef<SWidget> AADPHUD::MakeWardrobe()
{
	// the title screen's look (owner, 2026-11-12): the categories as menu bars on the left, and attached at the right a
	// bigger window showing what the open category holds, as tiles; you stand to the right of it all
	WardrobeBox = SNew(SBox).Visibility(EVisibility::Collapsed)
	[
		Neon::Panel(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(300)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Neon::Small(TEXT("Your office"))]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 18)[SNew(STextBlock).Text(FText::FromString(TEXT("WARDROBE"))).Font(Neon::Face(24, 120)).ColorAndOpacity(Neon::Cyan)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[Neon::Small(TEXT("Categories"), FLinearColor(Neon::Paper.R, Neon::Paper.G, Neon::Paper.B, 0.6f))]
					+ SVerticalBox::Slot().AutoHeight()[SAssignNew(WardrobeList, SVerticalBox)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 18, 0, 0)[Neon::Bar(TEXT("Close"), [this]() { CloseWardrobe(); })]
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(22, 0, 0, 0)
			[
				SNew(SBox).WidthOverride(620)
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(1, 1, 1, 0.035f)).Padding(18)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[Neon::Small(TEXT("What you can wear"))]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 14)[SNew(STextBlock).Font(Neon::Face(18, 100)).ColorAndOpacity(Neon::Paper).Text_Lambda([this]() { return FText::FromString(WardrobeCategory.ToUpper()); })]
						+ SVerticalBox::Slot().AutoHeight()[SAssignNew(WardrobeTiles, SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(10, 10))]
					]
				]
			]
		)
	];
	return WardrobeBox.ToSharedRef();
}

void AADPHUD::OpenWardrobe(AWardrobe* W)
{
	if (!W || bWardrobe || bHidden || !WardrobeList.IsValid()) return;
	bWardrobe = true;
	WardrobeOpen = W;
	W->SetOpen(true);
	Breadcrumb(TEXT("At your wardrobe"));
	const FVector Me = GetOwningPawn() ? GetOwningPawn()->GetActorLocation() : W->GetActorLocation();
	W->Dress(AWardrobe::Chosen(), Me);
	WardrobeCategory = TEXT("Outfits");
	// the menu is the page's (the title screen's own graphics, src/ui/wardrobe3d.ts), drawn see-through over the room
	MakeGameView();
	if (GameBox.IsValid()) GameBox->SetVisibility(EVisibility::Visible);
	FillWardrobe();
	WardrobeTicks = 0;
	W->Look(AWardrobe::EView::Body, GetOwningPlayerController());
	// your walking body away while the copy by the wardrobe stands for you (one of you in the picture, and less to draw)
	if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) if (AActor* H = Wk->HumanActor()) H->SetActorHiddenInGame(true);
	// the holographic map and the walking bar away while the wardrobe menu is up, back when it closes
	if (TopBar.IsValid()) TopBar->SetVisibility(EVisibility::Collapsed);
	UpdateMouse();
}

void AADPHUD::FillWardrobe()
{
	// the page's menu told what to show: every category, the open one, and what it holds (your real outfits for Outfits,
	// demo pieces in the others until the clothes are made), the one you wear marked
	if (!Browser.IsValid()) return;
	auto Q = [](const FString& In) { return In.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\"")); };
	FString Cats;
	for (const FString& C : AWardrobe::Categories()) Cats += FString::Printf(TEXT("%s\"%s\""), Cats.IsEmpty() ? TEXT("") : TEXT(","), *Q(C));
	FString Items;
	auto Item = [&](const FString& Label, const FString& Who, bool bOn, const FString& Note)
	{
		Items += FString::Printf(TEXT("%s{\"label\":\"%s\",\"who\":\"%s\",\"on\":%s,\"note\":\"%s\"}"), Items.IsEmpty() ? TEXT("") : TEXT(","), *Q(Label), *Q(Who), bOn ? TEXT("true") : TEXT("false"), *Q(Note));
	};
	if (WardrobeCategory == TEXT("Outfits"))
		for (const AWardrobe::FOutfit& O : AWardrobe::Outfits()) { const bool bOn = O.Who == AWardrobe::Chosen(); Item(O.Label, O.Who, bOn, bOn ? TEXT("wearing") : TEXT("yours")); }
	else
	{
		// demo pieces (owner, 2026-11-12): what the window will look like once the clothes are made
		static const TMap<FString, TArray<FString>> Demo = {
			{TEXT("Jackets"), {TEXT("Navy suit jacket"), TEXT("Charcoal blazer"), TEXT("Rain shell"), TEXT("Wool overcoat")}},
			{TEXT("Shirts"), {TEXT("White shirt"), TEXT("Light blue shirt"), TEXT("Grey tee"), TEXT("Polo, dark green")}},
			{TEXT("Trousers"), {TEXT("Navy suit trousers"), TEXT("Chinos, sand"), TEXT("Dark jeans")}},
			{TEXT("Shoes"), {TEXT("Black oxfords"), TEXT("Brown brogues"), TEXT("White trainers")}},
			{TEXT("Hats"), {TEXT("Flat cap"), TEXT("Beanie, grey")}},
			{TEXT("Sunglasses"), {TEXT("Aviators"), TEXT("Wayfarer, black")}},
			{TEXT("Ties"), {TEXT("Navy tie"), TEXT("Burgundy tie"), TEXT("Black bow tie")}}};
		if (const TArray<FString>* D = Demo.Find(WardrobeCategory)) for (const FString& Name : *D) Item(Name, FString(), false, TEXT("demo, coming"));
	}
	Browser->ExecuteJavascript(FString::Printf(TEXT("window.__ueWardrobe && window.__ueWardrobe('{\"cat\":\"%s\",\"cats\":[%s],\"items\":[%s]}')"), *Q(WardrobeCategory), *Cats, *Items).Replace(TEXT("\\\""), TEXT("\\\\\\\"")));
}

void AADPHUD::WardrobeFromPage(const FString& Action, const FString& Arg)
{
	if (!bWardrobe) return;
	AWardrobe* Wd = WardrobeOpen.Get();
	if (Action == TEXT("close")) { CloseWardrobe(); return; }
	if (Action == TEXT("category") && AWardrobe::Categories().Contains(Arg))
	{
		WardrobeCategory = Arg;
		FillWardrobe();
		if (Wd) Wd->Look(AWardrobe::ViewFor(Arg), GetOwningPlayerController());
	}
	if (Action == TEXT("wear") && Wd)
	{
		const FVector Me = GetOwningPawn() ? GetOwningPawn()->GetActorLocation() : Wd->GetActorLocation();
		Wd->Dress(Arg, Me);
		FillWardrobe();
	}
}

bool AADPHUD::OwnScreen() const { return bWhoAreYou || bStartLoad || SiteChoice.IsValid() || ADPCharacterCreate::IsUp(); }

bool AADPHUD::InAirport() const
{
	// (bWasGame: the menus were up until this very frame - the loading screen comes on the tick; bMenusPending: before the title)
	return !bGame && !bWasGame && !bMenusPending && !bLoading && !OwnScreen();
}

void AADPHUD::OpenSiteChoice()
{
	if (SiteChoice.IsValid() || !GEngine || !GEngine->GameViewport) return;
	SiteChoice = SNew(SSiteChoice);
	SiteChoice->OnPick = [this](const FString& Id)
	{
		CloseSiteChoice();
		if (Id == ADPSite::Id()) { bSitePicked = true; OpenWhoAreYou(); return; }
		// another site: chosen for good, and the world loads again there; the new career goes on after it (BeginPlay)
		ADPSite::Choose(Id);
		GConfig->SetBool(TEXT("ADP.Site"), TEXT("NewCareerNext"), true, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)), true, TEXT("Site=") + Id);
	};
	SiteChoice->OnBack = [this]()
	{
		CloseSiteChoice();
		if (Browser.IsValid()) Browser->ExecuteJavascript(TEXT("window.__ueNewGameCancel && window.__ueNewGameCancel()"));
	};
	GEngine->GameViewport->AddViewportWidgetContent(SiteChoice.ToSharedRef(), 60);
	FSlateApplication::Get().SetAllUserFocus(SiteChoice, EFocusCause::SetDirectly);
	if (APlayerController* PC = GetOwningPlayerController()) PC->SetShowMouseCursor(true);
	Breadcrumb(TEXT("A new career: where is your airport?"));
}

void AADPHUD::CloseSiteChoice()
{
	if (!SiteChoice.IsValid()) return;
	if (GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(SiteChoice.ToSharedRef());
	SiteChoice.Reset();
}

void AADPHUD::OpenWhoAreYou()
{
	if (bWhoAreYou || !Browser.IsValid()) return;
	// more than one airport site: where first (owner, 2026-11-20 - Iceland or Chablais Airport)
	if (!bSitePicked && ADPSite::All().Num() > 1) { OpenSiteChoice(); return; }
	bSitePicked = false;   // (the next new career asks again)
	bWhoAreYou = true; bWhoAreYouCreator = false; bWhoAreYouBack = false;
	// the menus' page stays up, see-through, over the 3D stage: the world drawn again behind it
	if (bViewer) CloseViewer();
	bGame = false;
	if (GameBox.IsValid()) GameBox->SetVisibility(EVisibility::Visible);
	if (TopBar.IsValid()) TopBar->SetVisibility(EVisibility::Collapsed);
	if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) if (AActor* H = Wk->HumanActor()) H->SetActorHiddenInGame(true);
	Breadcrumb(TEXT("A new career: who are you?"));
	ADPCharacterCreate::BuildConcept(GetWorld(), GetOwningPlayerController(), true);
	ADPCharacterCreate::Nobody();
	// the pets in the game, for the pet step's dogs and cats sections (found by themselves: Pets.h)
	Browser->ExecuteJavascript(TEXT("window.__uePets = ") + ADPPets::ListJson() + TEXT(";"));
	Browser->ExecuteJavascript(TEXT("window.__ueWhoAreYou && window.__ueWhoAreYou('choose')"));
	UpdateMouse();
}

void AADPHUD::WhoAreYouFromPage(const FString& Action, const FString& Arg)
{
	if (!bWhoAreYou) return;
	if (Action == TEXT("hover")) ADPCharacterCreate::Choose(Arg == TEXT("she"));
	else if (Action == TEXT("choose")) ADPCharacterCreate::Confirm(Arg == TEXT("she"));
	else if (Action == TEXT("back")) { ADPCharacterCreate::ClearCompany(); ADPCharacterCreate::Back(); bWhoAreYouBack = true; }
	else if (Action == TEXT("partner")) ADPCharacterCreate::ShowPartner(Arg == TEXT("married"));
	else if (Action == TEXT("pet"))
	{
		// "dog:GermanShepherd" (a model) or "dog:#8a6a45" (the stand-in's coat, for a kind with no model yet)
		FString Kind, Rest; if (!Arg.Split(TEXT(":"), &Kind, &Rest)) Kind = Arg;
		if (Rest.StartsWith(TEXT("#"))) ADPCharacterCreate::ShowPet(Kind, FString(), FLinearColor(FColor::FromHex(Rest)));
		else ADPCharacterCreate::ShowPet(Kind, Rest);
	}
	else if (Action == TEXT("cancel")) CloseWhoAreYou(false);
	else if (Action == TEXT("done")) CloseWhoAreYou(true, Arg);
}

void AADPHUD::CloseWhoAreYou(bool bGoOn, const FString& Difficulty)
{
	if (!bWhoAreYou) return;
	bWhoAreYou = false;
	// your pet (or none) kept, and sitting outside the terminal's main entrance for now (Pets.h)
	if (bGoOn) { ADPPets::Save(ADPCharacterCreate::PetChoice()); ADPPets::PlaceHome(GetWorld()); }
	ADPCharacterCreate::Teardown(GetWorld(), GetOwningPlayerController());
	if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) if (AActor* H = Wk->HumanActor()) H->SetActorHiddenInGame(false);
	if (Browser.IsValid())
	{
		Browser->ExecuteJavascript(TEXT("window.__ueWhoAreYouClose && window.__ueWhoAreYouClose()"));
		// on: the game's own new-game flow (the pilot, the airline, the Overview); back: the title screen
		const FString D = Difficulty.IsEmpty() ? TEXT("normal") : Difficulty.Left(12).Replace(TEXT("'"), TEXT(""));
		Browser->ExecuteJavascript(bGoOn ? FString::Printf(TEXT("window.__ueNewGameDone && window.__ueNewGameDone('%s', '%s')"), *D, ADPCharacterCreate::UiOnRight() ? TEXT("f") : TEXT("m")) : TEXT("window.__ueNewGameCancel && window.__ueNewGameCancel()"));
		if (bGoOn) { bNewCareer = true; SimDifficulty = D; StartUnrealLoad(); }   // (the loading screen, the game's own, from now on: NewGameLoad.cpp)
	}
	// the menus in front again (they were, before the stage)
	if (!bGame) ToggleGame();
}

void AADPHUD::CloseWardrobe()
{
	if (!bWardrobe) return;
	bWardrobe = false;
	if (AWardrobe* Wd = WardrobeOpen.Get()) { Wd->LookBack(GetOwningPlayerController()); Wd->SetOpen(false); }
	if (Browser.IsValid()) Browser->ExecuteJavascript(TEXT("window.__ueWardrobeClose && window.__ueWardrobeClose()"));
	if (!bGame && GameBox.IsValid()) GameBox->SetVisibility(EVisibility::Collapsed);
	if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) if (AActor* H = Wk->HumanActor()) H->SetActorHiddenInGame(false);
	if (TopBar.IsValid()) TopBar->SetVisibility(bGame ? EVisibility::Collapsed : EVisibility::Visible);
	WardrobeOpen = nullptr;
	WardrobeBox->SetVisibility(EVisibility::Collapsed);
	Breadcrumb(TEXT("In the 3D airport"));
	UpdateMouse();
}

void AADPHUD::ToggleSettings()
{
	if (bHidden) return;
	bSettings = !bSettings;
	// closed: the view is yours again (the middle mouse button works as before Settings opened)
	if (!bSettings) bPointer = false;
	Settings->SetVisibility(bSettings ? EVisibility::Visible : EVisibility::Collapsed);
	UpdateMouse();
}

TSharedRef<SWidget> AADPHUD::LevelRow(bool bBloomRow)
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	static const TCHAR* Names[] = {TEXT("OFF"), TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC")};
	for (int32 L = 0; L < 5; ++L)
		Row->AddSlot().AutoWidth().Padding(0, 0, 4, 0)
		[
			SNew(SButton)
			.ButtonColorAndOpacity_Lambda([this, L, bBloomRow]() { return (bBloomRow ? BloomLevel : BlurLevel) == L ? FLinearColor(0.1f, 0.45f, 0.75f, 1.f) : FLinearColor(0.05f, 0.2f, 0.36f, 0.9f); })
			.ContentPadding(FMargin(10, 4))
			.OnClicked_Lambda([this, L, bBloomRow]() { if (bBloomRow) SetBloom(L); else SetBlur(L); return FReply::Handled(); })
			[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Ink).Text(FText::FromString(Names[L]))]
		];
	return Row;
}

void AADPHUD::SetBloom(int32 Level)
{
	BloomLevel = FMath::Clamp(Level, 0, 4);
	static const int32 Q[] = {0, 1, 3, 4, 5};
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.BloomQuality"))) V->Set(Q[BloomLevel], ECVF_SetByGameSetting);
	GConfig->SetInt(TEXT("ADP.Graphics"), TEXT("Bloom"), BloomLevel, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AADPHUD::SetBlur(int32 Level)
{
	BlurLevel = FMath::Clamp(Level, 0, 4);
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality"))) V->Set(BlurLevel, ECVF_SetByGameSetting);
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DepthOfFieldQuality"))) V->Set(BlurLevel, ECVF_SetByGameSetting);
	ADPTalkCam::BlurWasSet();
	GConfig->SetInt(TEXT("ADP.Graphics"), TEXT("Blur"), BlurLevel, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AADPHUD::SetFrameGen(bool bOn)
{
	// (to-do 111, owner 2026-11-18: on and off live) one frame generation at a time. Choosing AMD's switches ours off at
	// once; AMD's itself runs live only when its display chain was put in at this start (ours not in place) - otherwise
	// it is kept for the next start.
	bFrameGen = bOn;
	if (bOn && ADPFrameGen::Enabled()) { ADPFrameGen::SetActive(false); GConfig->SetBool(TEXT("ADP.Graphics"), TEXT("OwnFrameGen"), false, GGameUserSettingsIni); }
	if (!ADPFrameGen::Installed())
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.FidelityFX.FI.Enabled"))) V->Set(bOn ? 1 : 0, ECVF_SetByGameSetting);
	GConfig->SetBool(TEXT("ADP.Graphics"), TEXT("FrameGeneration"), bOn, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AADPHUD::SetOwnFrameGen(bool bOn)
{
	GConfig->SetBool(TEXT("ADP.Graphics"), TEXT("OwnFrameGen"), bOn, GGameUserSettingsIni);
	if (bOn && bFrameGen) SetFrameGen(false);                // (one at a time: AMD's off)
	if (ADPFrameGen::Installed()) ADPFrameGen::SetActive(bOn);   // live, no restart (to-do 111)
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AADPHUD::ToggleBayDoors()
{
	// (gone: the bay doors work only from their panels now - owner, 2026-11-14)
}

void AADPHUD::EnterDrone()
{
	APlayerController* PC = GetOwningPlayerController();
	APawn* Me = GetOwningPawn();
	if (!PC || !Me || Drone.IsValid() || !Cast<AADPWalker>(Me)) return;   // (on foot only: not from a truck)
	if (HoloMap.IsValid() && HoloMap->IsFull()) ToggleMap();
	// the drone starts where your eyes are, looking the way you look
	FVector At = Me->GetPawnViewLocation(); FRotator Look = PC->GetControlRotation();
	if (PC->PlayerCameraManager) { At = PC->PlayerCameraManager->GetCameraLocation(); Look = PC->PlayerCameraManager->GetCameraRotation(); }
	FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADroneCam* D = GetWorld()->SpawnActor<ADroneCam>(At, FRotator(0.f, Look.Yaw, 0.f), S);
	if (!D) return;
	DroneFrom = Me; DroneFromLook = PC->GetControlRotation();
	D->OnLeave = [this]() { LeaveDrone(); };
	PC->Possess(D);
	PC->SetControlRotation(Look);
	if (PC->PlayerCameraManager) { PC->PlayerCameraManager->ViewPitchMin = -89.f; PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
	Drone = D;
	// the Buttons panel open with the drone's controls (as it was before once you land)
	bButtonsBeforeDrone = bButtonsOpen; bButtonsOpen = true;
	RefreshControls();
	UpdateMouse();
	ADP_LOG(TEXT("Drone mode: flying from %s"), *At.ToString());
}

void AADPHUD::LeaveDrone()
{
	if (!Drone.IsValid()) return;
	APlayerController* PC = GetOwningPlayerController();
	ADroneCam* D = Drone.Get();
	Drone = nullptr;
	if (PC && DroneFrom.IsValid()) { PC->Possess(DroneFrom.Get()); PC->SetControlRotation(DroneFromLook); if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
	D->Destroy();
	bButtonsOpen = bButtonsBeforeDrone;
	RefreshControls();
	UpdateMouse();
	ADP_LOG(TEXT("Drone mode: back on your feet"));
}

void AADPHUD::OnEscape()
{
	// up close at a jetway's monitor: Esc steps back
	if (HmiJ != INDEX_NONE) { EndHmi(); return; }
	// holding your tablet (its screen not open): Esc puts it away
	if (Tablet.IsValid() && TabWant > 0.5f && !bDevice) { ToggleTablet(); return; }
	// the jetway's control panel menu: Esc closes it
	if (bJetMenu) { CloseJetMenu(); return; }
	if (AADPPeople* Pp = AADPPeople::Get(GetWorld())) if (Pp->MenuOpen()) { Pp->Close(); return; }
	// at a door panel: Back takes your arm down and lets you go (DoorPanelUse.h)
	if (ADoorPanelUse::Leave()) return;
	if (bWhoAreYou) { CloseWhoAreYou(false); return; }
	// on the loading screen: straight back to the menus
	if (bStartLoad) return;   // (a career is being loaded: it goes on)
	if (bLoading) { StopLoading(); if (!bGame) ToggleGame(); return; }
	// the phone or a computer up: put away (the page handles its own Esc while it has the keys)
	if (bHirePage) { CloseHire(); return; }   // (the hire cards likewise)
	if (bMaintPage) { CloseMaint(); return; }   // (the Maintenance page likewise)
	if (bVehiclesPage) { CloseVehicles(); return; }   // (the Vehicles page first: back to the device's desktop)
	if (bDevice || PhoneDir != 0) { PutDeviceAway(); return; }
	// in the menus the page handles Esc itself (the Overview asks before leaving to the title screen)
	if (bGame) return;
	if (bHidden) { ShowUI(); return; }
	// in the 3D world: an open panel closes first, back into the 3D view
	if (HoloMap.IsValid() && HoloMap->IsFull()) { ToggleMap(); return; }
	if (bSettings) { ToggleSettings(); return; }
	if (bWardrobe) { CloseWardrobe(); return; }
	// flying the drone: back to where you stood
	if (Drone.IsValid()) { LeaveDrone(); return; }
	// following a flight in 3D (opened from the world map in the Overview): back out to the Overview (owner, 2026-11-18),
	// which you then leave to your tablet as always (its logo)
	if (bViewer) { ToggleGame(); return; }
	// nothing open: leave to the title screen? (owner 2026-11-18: the Overview opens only from your tablet and the PCs)
	ToggleGame();
	if (Browser.IsValid()) Browser->ExecuteJavascript(TEXT("window.__ueLeave3D && window.__ueLeave3D()"));
}

void AADPHUD::TogglePointer()
{
	// the phone in your hand: the middle mouse button swaps the "+" on its screen and looking round (owner, 2026-11-19)
	if (bPhoneHeld) { bPhoneLook = !bPhoneLook; PhPtrSent.Empty(); UpdateMouse(); return; }
	if (bGame || bHidden || bSettings) return;   // (with Settings open the pointer is free anyway)
	bPointer = !bPointer;
	UpdateMouse();
}

void AADPHUD::TogglePerf()
{
	bPerf = !bPerf;
	Perf->SetVisibility(bPerf ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
}

void AADPHUD::ToggleHide()
{
	// the pad in a vehicle: B held + the left shoulder is its high beams (to-do 283)
	if (AFireTruck* Ft = Cast<AFireTruck>(GetOwningPawn()); Ft && Ft->PadBeam()) return;
	if (AServiceDrive* Sv = Cast<AServiceDrive>(GetOwningPawn()); Sv && Sv->PadBeam()) return;
	if (bHidden) ShowUI(); else HideUI();
}

void AADPHUD::HideUI()
{
	bHidden = true;
	if (HoloMap->IsFull()) ToggleMap();
	if (bSettings) ToggleSettings();
	Root->SetVisibility(EVisibility::Collapsed);
}

void AADPHUD::ShowUI()
{
	if (AWashHose::Held()) return;   // (a double click while spraying)
	if (bHidden) { bHidden = false; Root->SetVisibility(EVisibility::SelfHitTestInvisible); return; }
	// Esc while a panel is open closes it
	if (bGame) ToggleGame();
	else if (bSettings) ToggleSettings();
	else if (HoloMap->IsFull()) ToggleMap();
}

TArray<TPair<FString, uint8>> AADPHUD::Calls;

TWeakObjectPtr<AADPHUD> AADPHUD::Current;

void AADPHUD::Announce(const FString& Words, uint8 Kind, bool bFirst)
{
	// (too many waiting: the last of the least important is left out - information first, then passengers, flights last)
	if (Calls.Num() >= 8)
	{
		int32 Out = INDEX_NONE;
		for (int32 i = Calls.Num() - 1; i >= 0; --i)
			if ((bFirst || Calls[i].Value > Kind) && (Out == INDEX_NONE || Calls[i].Value > Calls[Out].Value)) Out = i;
		ADP_LOG(TEXT("Announcer: too many waiting, left out: %s"), *(Out == INDEX_NONE ? Words : Calls[Out].Key).Left(90));
		if (Out != INDEX_NONE) Calls.RemoveAt(Out);
	}
	if (Calls.Num() < 8)
	{
		if (bFirst) Calls.Insert(TPair<FString, uint8>(Words, Kind), 0);
		else Calls.Add(TPair<FString, uint8>(Words, Kind));
		// (owner 2026-12-01) made ahead at once, first in Chatterbox's queue: ready by the time the call is due
		ADPChatterbox::Prepare(AnnouncerWords(Words), TEXT("ljspeech"), 0.4f, true);
	}
	// the same words, as text, in the game's messages on the Overview (heard only in the 3D view, read anywhere)
	if (AADPHUD* H = Current.Get())
		if (H->Browser.IsValid())
		{
			const FString Safe = Words.Replace(TEXT("\\"), TEXT(" ")).Replace(TEXT("'"), TEXT("\\'"));
			H->Browser->ExecuteJavascript(FString::Printf(TEXT("window.__ueNotice && window.__ueNotice(%d, '%s')"), int32(Kind), *Safe));
		}
}

void AADPHUD::PlayGong()
{
	// the classic airport call: two tones, E then C, made here (no recording needed); gentle on the ear (owner, 2026-11-09)
	if (!Gong)
	{
		Gong = NewObject<USoundWaveProcedural>(this);
		Gong->SetSampleRate(44100);
		Gong->NumChannels = 1;
		Gong->Duration = 1.6f;
		Gong->SoundGroup = SOUNDGROUP_Default;
		Gong->bLooping = false;
	}
	TArray<int16> Pcm;
	const int32 Rate = 44100;
	for (const float Hz : {659.f, 523.f})
		for (int32 i = 0; i < Rate * 0.8f; ++i)
		{
			const float T = i / float(Rate), Env = FMath::Exp(-T * 3.2f) * FMath::Min(1.f, T * 40.f);
			const float V = (FMath::Sin(2 * PI * Hz * T) + 0.12f * FMath::Sin(4 * PI * Hz * T)) * Env * 0.3f;
			Pcm.Add(int16(V * 32767));
		}
	Gong->ResetAudio();
	Gong->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));
	if (GongOut) GongOut->Stop();
	GongOut = UGameplayStatics::CreateSound2D(this, Gong, 1.f, 1.f, 0.f, nullptr, false, false);
	if (GongOut) { GongOut->SetVolumeMultiplier(FMath::Max(0.001f, CallGain())); GongOut->SetLowPassFilterEnabled(true); GongOut->SetLowPassFilterFrequency(ZoneMuffle()); GongOut->Play(); }
}

void AADPHUD::Interact()
{
	// up close at a jetway's monitor: E (the left mouse button, the pad's X) clicks what the "+" is over (to-do 115);
	// Esc, the pad's B or the screen's EXIT step back
	if (HmiJ != INDEX_NONE) { if (bHmiPointer) if (AJetwayHmi* L = AJetwayHmi::Get(GetWorld())) L->ClickCursor(); return; }
	// the phone in your hand: E / the left mouse button / the pad's X - the side button's highlighted item, else what the "+" is on
	if (bPhoneHeld) { if (!bPhoneLook && Browser.IsValid()) Browser->ExecuteJavascript(TEXT("(window.__uePhoneActivate && window.__uePhoneActivate()) || (window.__uePhoneClick && window.__uePhoneClick())")); return; }
	// holding your tablet: E brings it up close and its screen opens
	if (TabletUse()) return;
	// a screen in front of you (a desk's monitor, a timetable): the airline game on it
	APlayerController* PC = GetOwningPlayerController();
	if (bWardrobe) { CloseWardrobe(); return; }
	if (!PC || bGame || bDevice || PhoneDir != 0 || bSettings || bPointer || (HoloMap.IsValid() && HoloMap->IsFull())) return;
	// in a fire truck: E / X gets you out (FireTruck.h)
	if (AFireTruck* T = Cast<AFireTruck>(GetOwningPawn())) { if (!T->CabPress()) T->Exit(); return; }   // (E on a cab switch you look at presses it: FireTruckYou.cpp)
	// a vehicle's own control you look at (VehicleControls.h)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) && !Drone.IsValid() && !AWashHose::Held() && !ASeats::IsSitting() && !ADoorPanelUse::IsActive() && AVehicleControls::Interact(GetOwningPawn())) return;
	if (Cast<AServiceDrive>(GetOwningPawn()) && AHangarTow::YouCall(GetWorld())) return;   // (holding short on your own hangar tow: E calls the tower - HangarTow.h)
	if (AServiceDrive* T = Cast<AServiceDrive>(GetOwningPawn())) { T->Exit(); return; }   // (in a service vehicle: ServiceDrive.h)
	if (Drone.IsValid()) return;   // (a drone presses nothing)
	// the jetway's control panel menu open: E closes it (JetwayRigs.h)
	if (bJetMenu) { CloseJetMenu(); return; }
	// talking to someone: E closes it (People.h)
	if (AADPPeople* Pp = AADPPeople::Get(GetWorld())) if (Pp->MenuOpen()) { if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) Pp->Close(); return; }   // (not by a click beside the card)
	// at a door panel: E / the left mouse button presses the button your finger is on (DoorPanelUse.h)
	if (ADoorPanelUse::IsActive()) { ADoorPanelUse::Interact(GetOwningPawn(), nullptr); return; }
	// sitting: E / X stands you up (Seats.h)
	if (ASeats::IsSitting()) { ASeats::Interact(GetOwningPawn()); return; }
	// the wash hose in your hand: the left mouse button sprays (WashHose.h), E / X hangs it back up
	if (AWashHose::Held()) { if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) AWashHose::Interact(GetOwningPawn(), nullptr); return; }
	// at a work place of a job on one of your aircraft: E / X takes it beside the mechanics, or leaves yours (GSEMechYou.cpp)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) && !AGSE::MechPrompt().IsEmpty()) if (AGSE* Gm = AGSE::Find(GetWorld())) { FString Say; if (Gm->MechUse(GetOwningPawn(), Say)) { if (!Say.IsEmpty()) Hint(Say); return; } }
	FVector Eye; FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPInteract), false, GetOwningPawn());
	// reach counted from you, not from the camera: seen from behind (third person) the camera is metres back
	float InteractReach = 300.f;
	if (APawn* Me = GetOwningPawn())
	{
		InteractReach += FVector::Dist(Eye, Me->GetPawnViewLocation());
		if (AADPWalker* Wk = Cast<AADPWalker>(Me)) if (Wk->HumanActor()) Q.AddIgnoredActor(Wk->HumanActor());
	}
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look.Vector() * InteractReach, ECC_Visibility, Q) && Hit.GetComponent())
	{
		// a person you look at: talk to them (People.h)
		if (AADPPeople* Pp = AADPPeople::Get(GetWorld())) if (Pp->Find(Hit.GetActor())) { Pp->Open(Hit.GetActor()); return; }
		// a fire truck within reach: you get in (FireTruck.h)
		if (AFireTruck* T = AFireTruck::FromActor(Hit.GetActor())) { T->Enter(GetOwningPawn()); return; }
		// the wash hose on the fire station's wall: its gun into your hand (E / X only, not a click)
		if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) && AWashHose::Interact(GetOwningPawn(), Hit.GetActor())) return;
		// the office wardrobe: open, the outfits listed (Wardrobe.h)
		if (AWardrobe* Wd = Cast<AWardrobe>(Hit.GetActor())) { OpenWardrobe(Wd); return; }
		// your phone, the operations monitor, your office's computer (Devices.cpp)
		if (TryDevice(Hit)) return;
		// a baggage belt's start / stop button, or a bag on it (BaggageBelts.h)
		if (ABaggageBelts* Bb = ABaggageBelts::Get(GetWorld())) if (Bb->Interact(Hit.GetComponent(), Hit.ImpactPoint)) return;
		// a hangar door's control button (OPEN, CLOSE, STOP)
		if (AHangar* Hg = Cast<AHangar>(Hit.GetActor())) if (Hg->Press(Hit.GetComponent())) return;
		const FString N = Hit.GetComponent()->GetName();
		if (N.Contains(TEXT("screenPanel")) || N.Contains(TEXT("black"))) { ToggleGame(); return; }
	}
	// a person right by you that you face: talk to them
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) if (AADPPeople* Pp = AADPPeople::Get(GetWorld())) if (AActor* Who = Pp->Beside(GetOwningPawn())) { Pp->Open(Who); return; }
	// standing at a jetway's control panel (in its cab): its menu - Dock / Undock (owner, 2026-11-16)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton))
		if (AJetwayRigs* JR = AJetwayRigs::Get(GetWorld())) if (APawn* Me = GetOwningPawn())
		{
			const int32 J = JR->Nearest(Me->GetActorLocation(), 220.f);
			// (to-do 115: the console's screen is the jetway's HMI - E brings you up close to it)
			if (J != INDEX_NONE) { OpenHmi(J); return; }
		}
	// a hinged door you face: open or close it (only sliding doors open by themselves - owner's door rule, to-do 20)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) && ABabylonModel::UseDoor(GetOwningPawn())) { if (!ABabylonModel::UseNote.IsEmpty()) Hint(ABabylonModel::UseNote); return; }
	// a roller door you face (the baggage block's, ramp services 13's): up or down
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) && ARollerDoor::UseDoor(GetOwningPawn())) return;
	// a jetway's service door you face (it rides with the jetway: the jetways swing it)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton))
		if (AJetwayRigs* JRs = AJetwayRigs::Get(GetWorld())) if (APawn* MeD = GetOwningPawn())
			if (JRs->UseServiceDoor(MeD->GetActorLocation() - FVector(0, 0, MeD->GetSimpleCollisionHalfHeight()), MeD->GetControlRotation().Vector())) return;
	// a door panel by you: E steps up to it, your finger out (not a click)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) && ADoorPanelUse::Interact(GetOwningPawn(), nullptr)) return;
	// standing at the wash hose's hook: its gun
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) && AWashHose::Interact(GetOwningPawn(), nullptr)) return;
	// a belt's button right by you (BaggageBelts.h)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) if (ABaggageBelts* Bb = ABaggageBelts::Get(GetWorld())) if (APawn* Me = GetOwningPawn()) if (Bb->Interact(nullptr, Me->GetActorLocation() + Me->GetActorForwardVector() * 60.f)) return;
	// a coach's door or luggage bay you stand by (Coaches.h)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) if (ACoaches* Co = ACoaches::Find()) if (Co->Use(GetOwningPawn())) return;
	// a service vehicle's door you stand by (ServiceDrive.h): in, or why not
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) if (AGSE* Gs = const_cast<AGSE*>(AGSE::Find(GetWorld()))) { FString Say; if (Gs->SvcUse(GetOwningPawn(), Say)) { if (!Say.IsEmpty()) Hint(Say); return; } }
	// a chair, stool, bench or gate seat right by you: sit down (Seats.h)
	if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) && ASeats::Interact(GetOwningPawn())) return;
	// a fire truck right beside you that you face: in, even when the aim missed it
	if (AFireTruck* T = AFireTruck::Beside(GetOwningPawn())) T->Enter(GetOwningPawn());
}

namespace
{
	// the lounge stands on its own, high above the airport in clear air (no ground fog reaches it, nobody sees it from
	// the ground): closed in by its own walls and ceiling, its windows looking out on the Babylon edition's own apron
	// picture, lit by its own lamps, fire and picture lights
	const FVector LoungeAt(0, 0, 250000.f);
}

void AADPHUD::StartStressWalk()
{
	Breadcrumb(TEXT("The stress walk"));
	ShowTerminal();
	bStressFromTitle = true;
	ADPStressWalk::Begin(false);
}

void AADPHUD::ShowTerminal()
{
	Breadcrumb(TEXT("In the terminal (3D)"));
	if (bViewer) CloseViewer();
	if (bGame) ToggleGame();
	// back from the lounge: where you were in the terminal
	if (bInLounge)
	{
		bInLounge = false;
		if (APawn* P = GetOwningPawn())
		{
			P->TeleportTo(BeforeLounge.GetLocation(), BeforeLounge.Rotator());
			if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(BeforeLounge.Rotator());
		}
	}
}

void AADPHUD::OpenLounge()
{
	Breadcrumb(TEXT("In the lounge (3D)"));
	if (bGame) ToggleGame();
	APawn* P = GetOwningPawn();
	if (!P) return;
	if (!Lounge)
	{
		FActorSpawnParameters S;
		S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Lounge = GetWorld()->SpawnActor<ABabylonModel>(LoungeAt, FRotator::ZeroRotator, S);
		if (Lounge && !Lounge->Place(TEXT("Lounge"))) { Lounge->Destroy(); Lounge = nullptr; }
		if (Lounge) Lounge->AddLights(TEXT("Lounge"));
	}
	if (!Lounge) return;
	if (!bInLounge) { BeforeLounge = FTransform(P->GetControlRotation(), P->GetActorLocation()); bInLounge = true; }
	// on the welcome mat inside the doors, facing the windows, as in the Babylon edition (its (4.7, 4.7) in the room)
	const FRotator Face(0, -90.f, 0);
	P->TeleportTo(LoungeAt + FVector(470.f, 470.f, P->GetSimpleCollisionHalfHeight() + 20.f), Face);
	if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(Face);
}

void AADPHUD::OpenSite()
{
	Breadcrumb(TEXT("At the airport site (3D)"));
	ShowTerminal();
	OpenSiteStart();   // (a new game: outside the main hall; Continue / Load: where you were)
}

void AADPHUD::OpenTownPlace(const FString& Id)
{
	FVector At, Look;
	if (!ADPTown::Spot(Id, At, Look)) { ADP_WARN(TEXT("Town: no place '%s'"), *Id); return; }
	Breadcrumb(FString::Printf(TEXT("In town: %s"), *Id));
	ShowTerminal();
	GoTo(At, Look);
}

void AADPHUD::GoTo(const FVector& PlanAt, const FVector& PlanLook)
{
	if (AServiceDrive* Sd = Cast<AServiceDrive>(GetOwningPawn())) Sd->ExitNow();
	if (AFireTruck* T = Cast<AFireTruck>(GetOwningPawn())) T->ExitNow();   // out of a truck first: the quick-starts move you, not it
	APawn* P = GetOwningPawn();
	if (!P) return;
	if (bGame) ToggleGame();
	bInLounge = false;
	// the holographic map stays as it is (open, if you jumped from it) until you close it yourself
	// the floor under the spot (a trace down), the body standing on it, then moved out of anything it would touch
	const float Half = P->GetSimpleCollisionHalfHeight();
	FVector At = FTerminalPlan::ToWorld(PlanAt.X, PlanAt.Y, PlanAt.Z);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPGoTo), false, P);
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 150.f), At - FVector(0, 0, 300.f), ECC_Visibility, Q)) At = Hit.ImpactPoint;
	At.Z += Half + 5.f;
	const FVector Look = FTerminalPlan::ToWorld(PlanLook.X, PlanLook.Y, PlanLook.Z) - At;
	FRotator Rot = Look.Rotation();
	Rot.Roll = 0;
	GetWorld()->FindTeleportSpot(P, At, FRotator(0, Rot.Yaw, 0));
	P->TeleportTo(At, FRotator(0, Rot.Yaw, 0));
	if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(FMath::Clamp(Rot.Pitch, -20.f, 15.f), Rot.Yaw, 0));
}

// gate 4 upstairs: behind all the rows of seats (at the walkway side of the gate room), looking out through its big windows
// the tax free's way in, looking down its promenade; gate 13's room looking out at the A380 stand; the claim hall
void AADPHUD::GoTaxFree() { GoTo(FVector(-95.f, Plan.F2Y, 49.f), FVector(-150.f, Plan.F2Y + 1.6f, 40.f)); }
void AADPHUD::GoGate13() { GoTo(FVector(267.4f, Plan.F2Y, 70.f), FVector(289.4f, Plan.F2Y + 1.6f, 100.f)); }
void AADPHUD::GoClaim() { GoTo(FVector(-40.f, 0.f, 20.f), FVector(-40.f, 1.6f, 40.f)); }
// your office (owner 11-26): standing behind your own chair, then sat straight down on it (the seat's own sitting IK);
// a walking key stands you up as on any chair. The chair's point: Data/owner-office-points.json OC_SitPoint.
void AADPHUD::GoYourOffice()
{
	GoTo(FVector(121.05f, Plan.F2Y, 4.2f), FVector(118.f, Plan.F2Y + 1.6f, 4.2f));
	if (!ASeats::SitYours(GetOwningPawn(), FTerminalPlan::ToWorld(120.1104f, 6.57f, 4.1944f))) ADP_WARN(TEXT("HUD: your office - couldn't sit you in your chair, standing behind it"));
}
void AADPHUD::GoGate4() { GoTo(FVector(186.f, Plan.F2Y, 69.6f), FVector(186.f, Plan.F2Y + 1.6f, 90.f)); }
// out on the apron, looking at the terminal: gate 4, its jetway and a good part of the building in one view
void AADPHUD::GoApron() { GoTo(FVector(236.f, 0.f, 168.f), FVector(184.f, 5.f, 84.f)); }
// in front of the main entrance to the hall, at the kerb under the wave roof
void AADPHUD::GoEntrance() { GoTo(FVector(79.f, 0.f, -14.f), FVector(79.f, 1.7f, 10.f)); }
// the control tower (TowerADC): in the cab between the stair and the desks, looking out over the apron
void AADPHUD::GoTowerCab() { GoTo(FVector(ATowerADC::AtX + 2.9f, ATowerADC::CabY, ATowerADC::AtZ - 0.9f), FVector(ATowerADC::AtX + 60.f, ATowerADC::CabY + 1.6f, ATowerADC::AtZ + 4.f)); }
// on the balcony (the walkway round the cab), looking out east over the apron
void AADPHUD::GoTowerBalcony() { GoTo(FVector(ATowerADC::AtX + 6.4f, ATowerADC::CabY - 0.05f, ATowerADC::AtZ - 2.f), FVector(ATowerADC::AtX + 80.f, ATowerADC::CabY, ATowerADC::AtZ - 10.f)); }
// on the ground outside the tower's entrance, looking up at it
void AADPHUD::GoTowerFoot() { GoTo(FVector(ATowerADC::AtX - 14.f, 0.f, ATowerADC::AtZ + 3.f), FVector(ATowerADC::AtX, 14.f, ATowerADC::AtZ)); }
// a hangar: on the apron 38 m out on its lead-in line, looking straight at its doors (the whole front in view); inside,
// at the back of the hall looking out through the door; or in its annex's crew lounge
void AADPHUD::GoFireStation(int32 Where)
{
	// the approved sketch's own views (docs/fire-station/sketch/render.ts: bays, hero, inside), sketch metres to plan
	auto P = [](float Sx, float Sz) { return ADPFireStation::ToPlan(Sx, Sz); };
	FVector2D Eye, At; float AtH = 5.f;
	if (Where == 1) { Eye = P(-17.f, -21.f); At = P(9.f, 3.f); AtH = 5.f; }
	else if (Where == 2) { Eye = P(53.f, 21.f); At = P(ADPFireStation::BayX(1.5f), 6.f); AtH = 2.2f; }
	else if (Where == 3) { const float Hx = (ADPFireStation::BayX(3) + ADPFireStation::BayX(4)) * 0.5f; Eye = P(Hx - 2.5f, -4.5f); At = P(Hx, 0.f); AtH = 1.0f; }   // the wash hose on its wall
	else if (Where == 4) { Eye = P(46.f, -9.f); At = P(46.15f, -8.75f); AtH = 0.f; }      // looking down at your own body
	else { Eye = P(40.f, -36.f); At = P(40.f, 0.f); AtH = 5.2f; }
	GoTo(FVector(Eye.X, 0.f, Eye.Y), FVector(At.X, AtH, At.Y));
}

void AADPHUD::GoHangar(int32 I, int32 Where)
{
	if (!HangarAt.IsValidIndex(I)) return;
	const FHangarSpec& S = FHangarSpec::Get(HangarSize[I]);
	const float X = HangarAt[I].X, Y = HangarAt[I].Y, Door = Y + S.Lip();
	if (Where == 1) GoTo(FVector(X + 6.f, 0.f, Door + S.D - 6.f), FVector(X, 5.f, Door - 20.f));
	else if (Where == 2) { const float Ax = X - S.WallX(), Az = Door + S.Back() - AHangar::AnnexL; GoTo(FVector(Ax - 11.f, 0.f, Az + 1.5f), FVector(Ax - 5.f, 1.2f, Az + 10.f)); }
	else GoTo(FVector(X, 0.f, Y - 38.f), FVector(X, S.DH * 0.45f, Door));
}

void AADPHUD::OnGameState(const FString& Json)
{
	TSharedPtr<FJsonObject> O;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), O) || !O.IsValid()) return;
	FString Name, Money;
	O->TryGetStringField(TEXT("name"), Name);
	O->TryGetStringField(TEXT("money"), Money);
	Airline = Name;
	StatusLine = Name.IsEmpty() ? FString() : Name.ToUpper() + (Money.IsEmpty() ? FString() : TEXT("   ·   ") + Money);
}

void AADPHUD::ToggleButtons()
{
	if (bHidden) return;
	// one key: with the map full screen it opens or closes only the map's legend; anywhere else the Buttons panel
	if (HoloMap.IsValid() && HoloMap->IsFull()) { HoloMap->ToggleLegend(); return; }
	bButtonsOpen = !bButtonsOpen;
}

void AADPHUD::OnAnyKey(FKey Key)
{
	const bool bPad = Key.IsGamepadKey();
	if (bPad && ADPInput::CurrentPad() == ADPInput::EPad::None)
	{
		const ADPInput::EPad Found = ADPInput::DetectPad();
		ADPInput::CurrentPad() = Found == ADPInput::EPad::None ? ADPInput::EPad::Xbox : Found; // an XInput pad
	}
	ADPInput::UsingPad() = bPad;
}

void AADPHUD::RefreshControls()
{
	const bool bPad = ADPInput::UsingPad();
	const ADPInput::EPad Pad = ADPInput::CurrentPad();
	auto Row = [&](const ADPInput::FAction& A, bool bBoth)
	{
		TSharedRef<SHorizontalBox> R = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 2, 12, 2)
			[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).Text(FText::FromString(A.Name))];
		if (bBoth)
		{
			R->AddSlot().AutoWidth().Padding(0, 2, 6, 2)[ADPInput::Glyph(A, false, Pad)];
			if (Pad != ADPInput::EPad::None) R->AddSlot().AutoWidth().Padding(0, 2)[ADPInput::Glyph(A, true, Pad)];
		}
		else R->AddSlot().AutoWidth().Padding(0, 2)[ADPInput::Glyph(A, bPad, Pad)];
		return R;
	};
	if (ButtonsList.IsValid())
	{
		ButtonsList->ClearChildren();
		// flying the drone: its own controls
		for (const ADPInput::FAction& A : Drone.IsValid() ? ADPInput::DroneActions() : ADPInput::Actions())
			if (A.Name != TEXT("Buttons")) ButtonsList->AddSlot().AutoHeight()[Row(A, false)];
		// near the fire station: its bay doors' button
		// (the bay doors: only by their panels now, owner 2026-11-14 - no key)
		if (bNearPanel && !Drone.IsValid() && !ADoorPanelUse::IsActive()) ButtonsList->AddSlot().AutoHeight()[Row(ADPInput::PanelAction(), false)];
		// the wash hose: in your hand, or by its hook
		if ((bHoseHeld || bNearHose) && !Drone.IsValid()) for (const ADPInput::FAction& A : ADPInput::HoseActions(bHoseHeld, bNearHose)) ButtonsList->AddSlot().AutoHeight()[Row(A, false)];
		if ((bSeated || (bNearSeat && !bHoseHeld)) && !Drone.IsValid()) ButtonsList->AddSlot().AutoHeight()[Row(ADPInput::SeatAction(bSeated), false)];
		if (bNearDoor && !Drone.IsValid()) ButtonsList->AddSlot().AutoHeight()[Row(DoorWhat.IsEmpty() ? ADPInput::DoorAction(bDoorOpen) : ADPInput::UseAction(DoorWhat, bDoorOpen), false)];
	}
	if (SettingsControls.IsValid())
	{
		SettingsControls->ClearChildren();
		// in groups (owner, 2026-11-17): On foot, Driving, Fire truck, Flying, At the airport, Menus and interface, Other -
		// each action carries its group, a new one without finds its own by its name (InputGlyphs.cpp CategoryOf)
		const TArray<ADPInput::FAction> All = ADPInput::AllForSettings();
		for (const FString& G : ADPInput::Categories())
		{
			bool bFirst = true;
			for (const ADPInput::FAction& A : All)
			{
				if (A.Category != G) continue;
				if (bFirst) { SettingsControls->AddSlot().AutoHeight().Padding(0, 10, 0, 3)[Caption(G)]; bFirst = false; }
				SettingsControls->AddSlot().AutoHeight().Padding(10, 0, 0, 0)[Row(A, true)];
			}
		}
	}
	if (ButtonsHeaderGlyph.IsValid())
		if (const ADPInput::FAction* B = ADPInput::Find(TEXT("Buttons"))) ButtonsHeaderGlyph->SetContent(ADPInput::Glyph(*B, bPad, Pad));
	// the map's legend: what the symbols mean, and the controls that matter there
	if (HoloMap.IsValid())
	{
		TArray<FString> L = {TEXT("LEGEND"), TEXT("Bright lines: walls on this floor"), TEXT("Faint lines: the other floor"),
			TEXT("Squares: stairs and lifts"), TEXT("White arrow: you, and where you look"), TEXT("Orange line: your route")};
		if (const ADPInput::FAction* M = ADPInput::Find(TEXT("Map"))) L.Add(ADPInput::Label(*M, bPad, Pad) + TEXT(": open or close the map"));
		L.Add(TEXT("Click where you want to go: a route there"));
		const ADPInput::FAction* B = ADPInput::Find(TEXT("Buttons"));
		HoloMap->SetLegend(L, B ? ADPInput::Label(*B, bPad, Pad) : FString());
	}
}

// -UIPaxProps (the look check): two passengers in front of the camera, one with the phone out, one with the tablet
static void ADPPaxPropsLook(APlayerController* PC)
{
	static TArray<TWeakObjectPtr<AActor>> Pp;
	AADPPeople* People = PC ? AADPPeople::Get(PC->GetWorld()) : nullptr;
	if (!People || !PC->PlayerCameraManager) return;

	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator Look(0.f, PC->PlayerCameraManager->GetCameraRotation().Yaw, 0.f);
	const FVector Fwd = Look.Vector(), Right = FRotationMatrix(Look).GetUnitAxis(EAxis::Y);
	TArray<FString> Names; FString Text;
	if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/people-roster.json"))))
	{
		TArray<TSharedPtr<FJsonValue>> Rows;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Rows))
			for (const TSharedPtr<FJsonValue>& V : Rows) if (const TSharedPtr<FJsonObject> O = V->AsObject()) if (O->GetStringField(TEXT("role")) == TEXT("passenger")) Names.Add(O->GetStringField(TEXT("name")));
	}
	for (int32 n = 0; n < Names.Num() && Pp.Num() < 2; ++n)
	{
		const int32 i = Pp.Num();
		FVector At = Eye + Fwd * 240.f + Right * (i == 0 ? -45.f : 45.f);
		FHitResult H; if (PC->GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 100.f), At - FVector(0, 0, 500.f), ECC_Visibility)) At.Z = H.ImpactPoint.Z;
		// (a MetaHuman faces its actor's +y: turned to the camera, a little to the side)
		AActor* A = People->Spawn(Names[n], At, Look.Yaw + 180.f - 90.f + (i == 0 ? 20.f : -20.f));
		if (!A) continue;
		AADPPeople::FWho* W = People->Find(A); USkeletalMeshComponent* B = W ? W->Body : nullptr;
		UPaxAnimInstance::Install(B);
		APaxProps::Dress(A, B, 7 + i);
		if (i == 1) { APaxProps::GiveTablet(A); APaxProps::HoldTablet(A, true); } else APaxProps::HoldPhone(A, true);
		Pp.Add(A);
	}
	PC->SetControlRotation(FRotator(-8.f, Look.Yaw, 0.f));
	ADP_LOG(TEXT("UIPaxProps: %d passengers with their devices out"), Pp.Num());
}

// -UIPlanExec=3:r.Some~1|showflag.Other~0;7:... (with -UIPlanView): console commands given with a view, ~ for a space - settings compared in one run
static void PlanExec(APlayerController* PC, int32 View)
{
	FString Ex; TArray<FString> Es;
	if (!PC || !FParse::Value(FCommandLine::Get(), TEXT("UIPlanExec="), Ex, false)) return;
	Ex.ParseIntoArray(Es, TEXT(";"));
	for (const FString& E : Es)
	{
		FString At, Cmds; TArray<FString> Cs;
		if (!E.Split(TEXT(":"), &At, &Cmds) || FCString::Atoi(*At) != View) continue;
		Cmds.ReplaceInline(TEXT("~"), TEXT(" ")); Cmds.ParseIntoArray(Cs, TEXT("|"));
		for (const FString& C : Cs)
		{
			// trace~x~z: how high the ground stands there (the plan's metres), and what it is
			TArray<FString> T; C.ParseIntoArray(T, TEXT(" "));
			if (T.Num() >= 3 && T[0] == TEXT("trace"))
			{
				const FVector Pt = FTerminalPlan::ToWorld(FCString::Atof(*T[1]), 2.f, FCString::Atof(*T[2]));
				FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(PlanTrace), true);
				const bool bHit = PC->GetWorld()->LineTraceSingleByChannel(H, Pt, Pt - FVector(0, 0, 400.f), ECC_Visibility, Q);
				ADP_LOG(TEXT("PlanExec trace x %s z %s: %s"), *T[1], *T[2], bHit ? *FString::Printf(TEXT("%.2f cm, %s / %s"), H.ImpactPoint.Z, *GetNameSafe(H.GetActor()), *GetNameSafe(H.GetComponent())) : TEXT("nothing"));
				continue;
			}
			PC->ConsoleCommand(C); ADP_LOG(TEXT("PlanExec %d: %s"), View, *C);
		}
	}
}

void AADPHUD::Tick(float Dt)
{
	ADP_PERF_SCOPE("the interface and its checks (each frame)", 6.f);
	TickUnrealLoad(Dt);
	TickUpdateDownload(Dt);
	TickBoards(Dt);
	if (ResumeNewGameAt >= 0.f && bMenusReady && (ResumeNewGameAt += Dt) > 1.5f) { ResumeNewGameAt = -1.f; bSitePicked = true; OpenWhoAreYou(); }
	// the menus page sometimes starts without its link to the game (seen 11-30: the page loaded, but none of its messages
	// arrived and the title never came up): not ready 20 s after it was made = it is loaded again, up to 3 times
	{
		static const SWebBrowser* Watched = nullptr; static float Waited = 0.f; static int32 Reloads = 0;
		if (Browser.Get() != Watched) { Watched = Browser.Get(); Waited = 0.f; Reloads = 0; }
		if (Browser.IsValid() && !bMenusReady && Reloads < 3 && (Waited += Dt) > 20.f)
		{
			Waited = 0.f; ++Reloads;
			ADP_WARN(TEXT("Menus page: not ready 20 s after it opened (no link to the game) - loaded again (%d of 3)"), Reloads);
			Browser->Reload();
		}
	}
	// the sun's shadows follow what you do (owner, 2026-11-16): on foot or driving they reach about 2.6 km (the airport,
	// the town, the hills nearby - inside buildings exactly as before), flying, in the drone or the flight viewer, or
	// high above the ground, the full 42 km. (r.Shadow.Virtual.Clipmap.LastLevel: 18 = 2^18 cm, 22 = 2^22 cm; changed
	// on the fly, checked twice a second, set again if a quality change put it back)
	{
		static float ShadowCheck = 0.f;
		if ((ShadowCheck += Dt) >= 0.5f)
		{
			ShadowCheck = 0.f;
			bool bHigh = Drone.IsValid() || bViewer;
			if (!bHigh)
				if (APlayerController* PCs = GetOwningPlayerController())
					if (PCs->PlayerCameraManager)
					{
						const FVector Eye = PCs->PlayerCameraManager->GetCameraLocation();
						FHitResult H; FCollisionQueryParams Q(TEXT("ShadowReach"), false, PCs->GetPawn());
						bHigh = !GetWorld()->LineTraceSingleByChannel(H, Eye, Eye - FVector(0, 0, 30000.f), ECC_Visibility, Q);   // (over 300 m up)
					}
			if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Clipmap.LastLevel")))
			{
				const int32 Want = bHigh ? 22 : 18;
				if (V->GetInt() != Want) { V->Set(Want, ECVF_SetByCode); ADP_LOG(TEXT("Shadows: the sun's shadows reach %s"), bHigh ? TEXT("42 km (flying)") : TEXT("2.6 km (on foot or driving)")); }
			}
			// the lamps the same way (owner, 2026-11-16): drawn up to 150 m on foot or driving, 600 m flying; the big
			// floodlights (reach over 50 m: the masts lighting the apron) four times that, so a lit apron seen from afar
			// stays lit; a lamp with its own shorter limit keeps it. New lamps are caught every 5 s.
			static bool bLampsHigh = false; static float LampSweep = 99.f; static TMap<TWeakObjectPtr<ULocalLightComponent>, float> LampOwn;
			if (bHigh != bLampsHigh || (LampSweep += 0.5f) >= 5.f)
			{
				const bool bChanged = bHigh != bLampsHigh;
				bLampsHigh = bHigh; LampSweep = 0.f;
				int32 N = 0;
				for (TObjectIterator<ULocalLightComponent> It; It; ++It)
				{
					ULocalLightComponent* L = *It;
					if (!L || L->GetWorld() != GetWorld() || L->IsTemplate()) continue;
					float* Own = LampOwn.Find(L);
					if (!Own) Own = &LampOwn.Add(L, L->MaxDrawDistance);           // (its own limit, 0 = none)
					else if (!bChanged) continue;
					const float Base = (L->AttenuationRadius > 5000.f ? 4.f : 1.f) * (bHigh ? 60000.f : 15000.f);
					const float Limit = *Own > 0.f ? FMath::Min(*Own, Base) : Base;
					if (!FMath::IsNearlyEqual(L->MaxDrawDistance, Limit)) { L->MaxDrawDistance = Limit; L->MaxDistanceFadeRange = Limit * 0.2f; L->MarkRenderStateDirty(); ++N; }
				}
				if (N) ADP_LOG(TEXT("Lamps: %d set to %s"), N, bHigh ? TEXT("600 m (floodlights 2.4 km, flying)") : TEXT("150 m (floodlights 600 m, on foot or driving)"));
			}
		}
	}
	// the stress walk: its steps; started from the title screen, back to the title at its end with what it found
	{
		const bool bWas = ADPStressWalk::Active();
		ADPStressWalk::Tick(GetWorld(), GetOwningPlayerController(), Dt);
		if (bWas && !ADPStressWalk::Active() && bStressFromTitle)
		{
			bStressFromTitle = false;
			if (!bGame) ToggleGame();
			if (Browser.IsValid())
			{
				FString R = ADPPerfLog::Report().ReplaceCharWithEscapedChar();
				R.ReplaceInline(TEXT("'"), TEXT("\'"));
				Browser->ExecuteJavascript(FString::Printf(TEXT("window.__ueStressReport && window.__ueStressReport('%s')"), *R));
			}
		}
	}
	if (bWardrobe && (++WardrobeTicks == 20 || WardrobeTicks == 90)) FillWardrobe();
	// within 25 m of the fire station (on foot or driving): the bay doors' button works and shows in the Buttons panel
	{
		const APawn* Me = GetOwningPawn();
		const bool bNear = Me && !Drone.IsValid() && AFireStationDoors::InReach(Me->GetActorLocation());
		if (bNear != bNearStation) { bNearStation = bNear; RefreshControls(); }
		const bool bByPanel = Me && !Drone.IsValid() && ADoorPanelUse::NearPanel(Me->GetActorLocation());
		if (bByPanel != bNearPanel) { bNearPanel = bByPanel; RefreshControls(); }
		const bool bHeld = AWashHose::Held() != nullptr;
		const bool bByHose = Me && !Drone.IsValid() && AWashHose::NearHook(Me->GetActorLocation());
		if (bHeld != bHoseHeld || bByHose != bNearHose) { bHoseHeld = bHeld; bNearHose = bByHose; RefreshControls(); }
		const bool bSat = ASeats::IsSitting(), bBySeat = !bSat && Me && !Drone.IsValid() && ASeats::NearSeat(Me->GetActorLocation());
		if (bSat != bSeated || bBySeat != bNearSeat) { bSeated = bSat; bNearSeat = bBySeat; RefreshControls(); }
		bool bDOpen = false;
		FString What;
		bool bByDoor = Me && !Drone.IsValid() && !bSat && !bHeld && ABabylonModel::UseNear(Me->GetPawnViewLocation(), Me->GetControlRotation().Vector(), What, bDOpen);
		if (!bByDoor) bByDoor = Me && !Drone.IsValid() && !bSat && !bHeld && ABabylonModel::DoorNear(Me->GetActorLocation() - FVector(0, 0, Me->GetSimpleCollisionHalfHeight()), Me->GetControlRotation().Vector(), bDOpen);
		if (!bByDoor && Me && !Drone.IsValid() && !bSat && !bHeld)
			if (AJetwayRigs* JRs = AJetwayRigs::Get(GetWorld())) bByDoor = JRs->ServiceDoorNear(Me->GetActorLocation() - FVector(0, 0, Me->GetSimpleCollisionHalfHeight()), Me->GetControlRotation().Vector(), bDOpen);
		if (!bByDoor && Me && !Drone.IsValid() && !bSat && !bHeld) bByDoor = ARollerDoor::DoorNear(GetWorld(), Me->GetActorLocation() - FVector(0, 0, Me->GetSimpleCollisionHalfHeight()), Me->GetControlRotation().Vector(), bDOpen);
		if (bByDoor != bNearDoor || (bByDoor && (bDOpen != bDoorOpen || What != DoorWhat))) { bNearDoor = bByDoor; bDoorOpen = bDOpen; DoorWhat = What; RefreshControls(); }
	}
	// the stage's transition over: the creator's panel on the free side
	if (bWhoAreYou && !bWhoAreYouCreator && ADPCharacterCreate::Done() && Browser.IsValid())
	{
		bWhoAreYouCreator = true;
		Browser->ExecuteJavascript(FString::Printf(TEXT("window.__ueWhoAreYou && window.__ueWhoAreYou('creator', '%s')"), ADPCharacterCreate::UiOnRight() ? TEXT("right") : TEXT("left")));
	}
	// Back's reverse over: the choice again, the chosen one still in the light
	if (bWhoAreYou && bWhoAreYouBack && ADPCharacterCreate::Choosing() && Browser.IsValid())
	{
		bWhoAreYouBack = false; bWhoAreYouCreator = false;
		Browser->ExecuteJavascript(FString::Printf(TEXT("window.__ueWhoAreYou && window.__ueWhoAreYou('choose', '%s')"), ADPCharacterCreate::UiOnRight() ? TEXT("she") : TEXT("he")));
	}   // (the page's menu again once the page is surely up)
	// from the menus into the 3D airport: the loading screen until everything is in (test runs skip it)
	{
		static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("UIShot")) && !FParse::Param(FCommandLine::Get(), TEXT("UILoading"));
		// (not for the new career's stage: the menus' page is still up over it - the airport's loading screen stood over "who
		//  are you" for 17 s, owner's log 2026-11-22 13:26)
		if (bWasGame && !bGame && !bWhoAreYou && !bTest) StartLoading();
		if (bGame && bLoading && !bStartLoad) StopLoading();
		// the title's film only behind the title: not over the stage, the loading or the airport, and not playing on unseen
		ADPTitleBg::Hold(!bGame || bWhoAreYou || bStartLoad);
		bWasGame = bGame;
		TickLoading(Dt);
		TickDevice(Dt);
		TickTablet(Dt);
		if (bPoseLive && (PoseLeft -= Dt) <= 0.f) { PoseLeft = 5.f; SavePose(); }
		if (HintLeft > 0.f) HintLeft -= Dt;
		if (AFireTruck* Ft = Cast<AFireTruck>(GetOwningPawn())) if (const FString Cp = Ft->CabPrompt(); !Cp.IsEmpty()) { HintText = Cp; HintLeft = 0.25f; }   // (the fire truck's cab switch you look at)
		AVehicleControls::Get(GetWorld()); if (const FString Vc = AVehicleControls::Prompt(); !Vc.IsEmpty() && !Drone.IsValid()) { HintText = Vc; HintLeft = 0.25f; }   // (a vehicle's control you look at)
		// our frame generation makes no in-between pictures while a menu is up (owner, 2026-11-17: scrolling flickered)
		ADPFrameGen::Hold(bGame || bLoading || bDevice || bSettings || bWardrobe || bWhoAreYou || bJetMenu || (HoloMap.IsValid() && HoloMap->IsFull()));
		// the fire station on the holographic map
		if (!bFireOnMap && HoloMap.IsValid()) { TArray<FVector4f> W, D; ADPFireStation::MapOutline(W, D); HoloMap->AddHangar(TEXT("FIRE STATION"), W, D); bFireOnMap = true; }
		// the hangars on the holographic map, once they stand (H1, H2, H3 from west to east, as the airfield lists them)
		if (!bHangarsOnMap && HoloMap.IsValid())
		{
			TArray<AHangar*> Hs;
			for (TActorIterator<AHangar> It(GetWorld()); It; ++It) Hs.Add(*It);
			if (Hs.Num())
			{
				Hs.Sort([](const AHangar& A, const AHangar& B) { return A.GetActorLocation().X < B.GetActorLocation().X; });
				for (int32 i = 0; i < Hs.Num(); ++i) { TArray<FVector4f> W, D; Hs[i]->MapOutline(W, D); HoloMap->AddHangar(FString::Printf(TEXT("HANGAR H%d"), i + 1), W, D); }
				ADP_LOG(TEXT("Holomap: %d hangars on the map"), Hs.Num());
				bHangarsOnMap = true;
			}
		}
	}
	// while the menus fill the screen (opaque: nothing of the 3D world shows), the 3D world isn't drawn behind them, so
	// the title screen and the menus run as smoothly as on Android (two engines drawing at once made them stutter)
	if (GEngine && GEngine->GameViewport)
	{
		// (also hidden until the menus are up: the airport never shows before the start's loading screen - owner, 2026-11-15)
		const bool bBehind = (bGame && GameBox.IsValid() && GameBox->GetVisibility() == EVisibility::Visible) || (bMenusPending || (!bMenusReady && !FParse::Param(FCommandLine::Get(), TEXT("PhotoTour")) && !FParse::Param(FCommandLine::Get(), TEXT("UIChablais"))));
		if (GEngine->GameViewport->bDisableWorldRendering != bBehind) GEngine->GameViewport->bDisableWorldRendering = bBehind;
	}
	// stuck inside something: the panel (and the pointer free to click it); gone again once you move
	if (UnstuckPanel.IsValid())
	{
		const bool bStuck = IsStuck(Dt);
		const bool bShown = UnstuckPanel->GetVisibility() == EVisibility::Visible;
		if (bStuck && !bShown) { UnstuckPanel->SetVisibility(EVisibility::Visible); if (APlayerController* PC = GetOwningPlayerController()) { PC->SetShowMouseCursor(true); PC->SetInputMode(FInputModeGameAndUI()); } }
		else if (!bStuck && bShown && StuckFor == 0.f && !bPointer) { UnstuckPanel->SetVisibility(EVisibility::Collapsed); UpdateMouse(); }
	}
	Super::Tick(Dt);
	// using something (a device, the wardrobe, a jetway's panel, the game screen, talking to someone): no outlines meanwhile
	{ AADPPeople* Pq = AADPPeople::Get(GetWorld()); AInteractOutline::bBusy = bGame || bDevice || PhoneDir != 0 || bWardrobe || bJetMenu || (Pq && Pq->MenuOpen()); }
	// the people menu opened or closed (by E, by walking away): the mouse pointer with it
	if (AADPPeople* Pp = AADPPeople::Get(GetWorld())) if (Pp->MenuOpen() != bPeopleMenuWas) { bPeopleMenuWas = Pp->MenuOpen(); UpdateMouse(); if (bPeopleMenuWas) if (APlayerController* TalkPC = GetOwningPlayerController()) TalkPC->FlushPressedKeys(); }
	// (the menus opened once the airport has loaded: a couple of frames after the loading frame, see BeginPlay)
	if (bMenusPending && ++MenusWaitFrames >= 3) { bMenusPending = false; if (!bGame) ToggleGame(); }
	// the controller to the menus' page whenever it changes (and once more, all released, when they close)
	if (PadToMenus.IsValid() && PadToMenus->bDirty && Browser.IsValid() && (bGame || bPadSent))
	{
		const ADPInput::EPad Pad = ADPInput::CurrentPad();
		const TCHAR* Id = Pad == ADPInput::EPad::PlayStation ? TEXT("DualSense Wireless Controller (STANDARD GAMEPAD Vendor: 054c Product: 0ce6)")
			: Pad == ADPInput::EPad::Generic ? TEXT("Controller (STANDARD GAMEPAD)") : TEXT("Xbox Controller (STANDARD GAMEPAD Vendor: 045e)");
		FString Ax, Bt;
		for (int32 i = 0; i < 4; ++i) Ax += FString::Printf(TEXT("%s%.3f"), i ? TEXT(",") : TEXT(""), PadToMenus->Axes[i]);
		for (int32 i = 0; i < 17; ++i) Bt += FString::Printf(TEXT("%s%.3f"), i ? TEXT(",") : TEXT(""), PadToMenus->Buttons[i]);
		Browser->ExecuteJavascript(FString::Printf(TEXT("window.__uePad && window.__uePad('%s',[%s],[%s])"), Id, *Ax, *Bt));
		PadToMenus->bDirty = false;
		bPadSent = bGame;
	}
	// the updater's state to the menus' Settings > Updates, whenever it changes
	if (Browser.IsValid())
	{
		const bool bCan = !UpdateBusy && (UpdateChain.Num() || !UpdateFullUrl.IsEmpty());
		const FString Now = FString::Printf(TEXT("%s|%d|%d|%.3f|%.1f"), *UpdateStatus, bCan ? 1 : 0, UpdateBusy ? 1 : 0, UpdateFrac, UpdateSpeed / 1048576.0);
		// (progress at most 5 times a second; anything else at once)
		const double Tnow = FPlatformTime::Seconds();
		const bool bOnlyProgress = UpdateBusy && Now.Left(Now.Find(TEXT("|"))) .StartsWith(TEXT("Downloading")) && UpdateSent.StartsWith(TEXT("Downloading"));
		if (Now != UpdateSent && (!bOnlyProgress || Tnow - UpdateSentAt > 0.2))
		{
			UpdateSent = Now; UpdateSentAt = Tnow;
			const FString Safe = UpdateStatus.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("'"), TEXT("\\'"));
			Browser->ExecuteJavascript(FString::Printf(TEXT("window.__ueUpdate && window.__ueUpdate('%s', %s, %s, '%s', %.4f, %.2f)"), *Safe, bCan ? TEXT("true") : TEXT("false"), UpdateBusy ? TEXT("true") : TEXT("false"), *UpdaterVersion(), UpdateFrac, UpdateSpeed / 1048576.0));
		}
	}
	// the symbols follow the device in use
	if (bShownPad != ADPInput::UsingPad() || ShownPadKind != uint8(ADPInput::CurrentPad()))
	{
		bShownPad = ADPInput::UsingPad();
		ShownPadKind = uint8(ADPInput::CurrentPad());
		RefreshControls();
	}
	// -UIPack: the announcement preview pack, then the game closes
	if (FParse::Param(FCommandLine::Get(), TEXT("UIPack"))) { static bool bDone = false; if (!bDone) { bDone = true; WritePreviewPack(); ADP_SHOT_EXIT(); } }
	// -UINewGame: the new career's whole path, walked by itself
	{ static const bool bNg = FParse::Param(FCommandLine::Get(), TEXT("UINewGame")) || FParse::Param(FCommandLine::Get(), TEXT("UIContinueGame")); if (bNg) TestNewGame(Dt); }
	// -UIShot: one picture with the interface showing (the title screen), then the game closes (a check of the interface)
	static float ShotClock = 0;
	if (FParse::Param(FCommandLine::Get(), TEXT("UIShot")))
	{
		const float Before = ShotClock;
		ShotClock += Dt;
		if (Before < 45.f && ShotClock >= 45.f) FScreenshotRequest::RequestScreenshot(TEXT("TitleScreen"), true, false);
		// -UIOverview: then Continue game, and a picture of the Overview (your airline's screen)
		const bool bOverview = FParse::Param(FCommandLine::Get(), TEXT("UIOverview"));
		if (bOverview && Before < 50.f && ShotClock >= 50.f && Browser.IsValid())
			Browser->ExecuteJavascript(TEXT("(function(){var b=document.querySelector('[data-id=\"game:continue\"]');if(b)b.click();})()"));
		if (bOverview && Before < 70.f && ShotClock >= 70.f) Announce(TEXT("This is a passenger announcement. Would passenger Ms Anna Hansen, travelling to Copenhagen, please contact the information desk in the main hall. Thank you."), 2);
		if (bOverview && Before < 85.f && ShotClock >= 85.f) FScreenshotRequest::RequestScreenshot(TEXT("Overview"), true, false);
		// -UILounge: the lounge opened as the title screen's Lounge does, and a picture of it
		const bool bLounge = FParse::Param(FCommandLine::Get(), TEXT("UILounge"));
		if (bLounge && Before < 48.f && ShotClock >= 48.f) OpenLounge();
		if (bLounge && Before < 75.f && ShotClock >= 75.f) FScreenshotRequest::RequestScreenshot(TEXT("Lounge"), true, false);
		// -UICall: one passenger call, to hear the announcer
		if (FParse::Param(FCommandLine::Get(), TEXT("UICall")) && Before < 40.f && ShotClock >= 40.f)
			if (bGame) ToggleGame();
		if (FParse::Param(FCommandLine::Get(), TEXT("UICall")) && Before < 40.f && ShotClock >= 40.f)
			Announce(TEXT("This is a passenger announcement. Would passenger Ms Anna Hansen, travelling to Copenhagen, please contact the information desk in the main hall. Thank you."), 2);
		// -UIWalk: out of the menus, W held for two seconds as a real key press arrives, then the middle mouse twice;
		// the log says how far you walked and whether the pointer freed and came back
		if (FParse::Param(FCommandLine::Get(), TEXT("UIWalk")))
		{
			static FVector WalkFrom;
			APlayerController* PC = GetOwningPlayerController();
			APawn* Me = GetOwningPawn();
			if (Before < 46.f && ShotClock >= 46.f) { ShowTerminal(); if (Me) WalkFrom = Me->GetActorLocation(); }
			if (PC && Before < 47.f && ShotClock >= 47.f) PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Pressed, 1.f));
			if (PC && Before < 49.f && ShotClock >= 49.f)
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Released, 0.f));
				ADP_LOG(TEXT("Walk test: moved %.0f cm with W"), Me ? FVector::Dist2D(Me->GetActorLocation(), WalkFrom) : -1.f);
				FPointerEvent Mid(0, FVector2D(400, 300), FVector2D(400, 300), TSet<FKey>({EKeys::MiddleMouseButton}), EKeys::MiddleMouseButton, 0, FModifierKeysState());
				FSlateApplication::Get().ProcessMouseButtonDownEvent(nullptr, Mid);
				FSlateApplication::Get().ProcessMouseButtonUpEvent(Mid);
				ADP_LOG(TEXT("Walk test: middle mouse once: pointer %s"), bPointer ? TEXT("free") : TEXT("not free"));
				FSlateApplication::Get().ProcessMouseButtonDownEvent(nullptr, Mid);
				FSlateApplication::Get().ProcessMouseButtonUpEvent(Mid);
				ADP_LOG(TEXT("Walk test: middle mouse twice: pointer %s, looking %s"), bPointer ? TEXT("free") : TEXT("captured"), PC->IsLookInputIgnored() ? TEXT("off") : TEXT("on"));
				// also to a file (a release build keeps no log)
				FFileHelper::SaveStringToFile(FString::Printf(TEXT("moved %.0f cm; pointer after two middle clicks: %s; looking %s"), Me ? FVector::Dist2D(Me->GetActorLocation(), WalkFrom) : -1.f, bPointer ? TEXT("free") : TEXT("captured"), PC->IsLookInputIgnored() ? TEXT("off") : TEXT("on")), *(FPaths::ProjectSavedDir() / TEXT("WalkTest.txt")));
			}
		}
		// -UIShortcuts: the map's three shortcuts in turn, a picture of each
		const bool bShort = FParse::Param(FCommandLine::Get(), TEXT("UIShortcuts"));
		if (bShort)
		{
			// test pictures in daylight (the real sun may be down); and where each jump really put you
			if (Before < 1.f && ShotClock >= 1.f) { ASunClock::HourOverride = 12.f; ASunClock::Refresh(); }
			for (const float At : {48.f, 58.f, 68.f})
				if (Before < At && ShotClock >= At)
					if (const APawn* Me = GetOwningPawn())
					{
						const FVector L = Me->GetActorLocation();
						ADP_LOG(TEXT("Shortcut test: at plan x %.1f z %.1f, feet %.2f m"), L.X / 100.f, -L.Y / 100.f, (L.Z - Me->GetSimpleCollisionHalfHeight()) / 100.f);
					}
			if (Before < 46.f && ShotClock >= 46.f) GoGate4();
			if (Before < 54.f && ShotClock >= 54.f) FScreenshotRequest::RequestScreenshot(TEXT("ShortcutGate4"), true, false);
			if (Before < 56.f && ShotClock >= 56.f) GoApron();
			if (Before < 64.f && ShotClock >= 64.f) FScreenshotRequest::RequestScreenshot(TEXT("ShortcutApron"), true, false);
			if (Before < 66.f && ShotClock >= 66.f) GoEntrance();
			if (Before < 74.f && ShotClock >= 74.f) FScreenshotRequest::RequestScreenshot(TEXT("ShortcutEntrance"), true, false);
		}
		// -UIHall: the main hall under the wave roof with its lights, after dark (the real time now) and at midday
		const bool bHall = FParse::Param(FCommandLine::Get(), TEXT("UIHall"));
		if (bHall)
		{
			if (Before < 46.f && ShotClock >= 46.f) { ASunClock::HourOverride = 21.f; ASunClock::Refresh(); GoTo(FVector(60.f, 0.f, 3.f), FVector(88.f, 7.f, 26.f)); }
			if (Before < 56.f && ShotClock >= 56.f) FScreenshotRequest::RequestScreenshot(TEXT("HallEvening"), false, false);
			if (Before < 57.f && ShotClock >= 57.f) { ASunClock::HourOverride = 12.f; ASunClock::Refresh(); }
			if (Before < 66.f && ShotClock >= 66.f) FScreenshotRequest::RequestScreenshot(TEXT("HallMidday"), false, false);
			// and the long walkway upstairs, looking up at its glass roof (midday)
			if (Before < 67.f && ShotClock >= 67.f) GoTo(FVector(150.f, Plan.F2Y, 57.f), FVector(150.f, Plan.F2Y + 9.f, 62.f));
			if (Before < 70.f && ShotClock >= 70.f) if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(60.f, PC->GetControlRotation().Yaw, 0));
			if (Before < 75.f && ShotClock >= 75.f) FScreenshotRequest::RequestScreenshot(TEXT("WalkwayRoof"), false, false);
			// the walkway's wood floor and its strip lamps (evening, so the lamps' own light shows), then gate 4's floor
			if (Before < 76.f && ShotClock >= 76.f) { ASunClock::HourOverride = 19.5f; ASunClock::Refresh(); if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(-8.f, 0.f, 0)); }
			if (Before < 84.f && ShotClock >= 84.f) FScreenshotRequest::RequestScreenshot(TEXT("WalkwayFloor"), false, false);
			if (Before < 85.f && ShotClock >= 85.f) { ASunClock::HourOverride = 12.f; ASunClock::Refresh(); GoGate4(); if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(-25.f, PC->GetControlRotation().Yaw, 0)); }
			if (Before < 93.f && ShotClock >= 93.f) FScreenshotRequest::RequestScreenshot(TEXT("Gate4Floor"), false, false);
			if (Before < 94.f && ShotClock >= 94.f) if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(50.f, PC->GetControlRotation().Yaw, 0));
			if (Before < 100.f && ShotClock >= 100.f) FScreenshotRequest::RequestScreenshot(TEXT("Gate4Ceiling"), false, false);
		}
		// (each subject of -UIShot its own function, in this order: one Tick of 3,300 lines had grown too big for the compiler to optimise)
		TickShotsBuildings(Dt, Before, ShotClock);
		TickShotsGround(Dt, Before, ShotClock);
		TickShotsJetways(Dt, Before, ShotClock);
		TickShotsRides(Dt, Before, ShotClock);
		TickShotsScreens(Dt, Before, ShotClock);
		TickShotsLooks(Dt, Before, ShotClock);
		if (TickShotsDrives(Dt, Before, ShotClock)) return;
		TickShotsHalls(Dt, Before, ShotClock);
		// -UISite: outside at the kerb (the light, the sky, the credits), and a picture
		const bool bSite = FParse::Param(FCommandLine::Get(), TEXT("UISite"));
		if (bSite && Before < 48.f && ShotClock >= 48.f) { OpenSite(); if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(5.f, 90.f, 0)); }
		if (bSite && Before < 58.f && ShotClock >= 58.f) FScreenshotRequest::RequestScreenshot(TEXT("Site"), true, false);
		// -UIDoor: walk up to a sliding entrance door (it should open), and a picture of it
		const bool bDoor = FParse::Param(FCommandLine::Get(), TEXT("UIDoor"));
				if (bDoor && ((Before < 48.f && ShotClock >= 48.f) || (Before < 54.f && ShotClock >= 54.f)))
		{
			const float Back = ShotClock < 50.f ? 600.f : 200.f;   // first from 6 m (shut), then from 2 m (open)
			if (bGame) ToggleGame();
			FVector At;
			for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It)
				if (It->SlidingDoorAt(At))
					if (APawn* Me = GetOwningPawn())
					{
						const FVector From = At + FVector(0, Back, Me->GetSimpleCollisionHalfHeight() + 10.f);
						const FRotator Look = (At + FVector(0, 0, 150.f) - From).Rotation();
						Me->TeleportTo(From, FRotator(0, Look.Yaw, 0));
						if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(Look);
						break;
					}
		}
		if (bDoor && Before < 52.f && ShotClock >= 52.f) FScreenshotRequest::RequestScreenshot(TEXT("DoorShut"), true, false);
		if (bDoor && Before < 58.f && ShotClock >= 58.f) FScreenshotRequest::RequestScreenshot(TEXT("DoorOpen"), true, false);
		if (!FParse::Param(FCommandLine::Get(), TEXT("UIPetStep")) && !FParse::Param(FCommandLine::Get(), TEXT("UIJwWalls")) && !FParse::Param(FCommandLine::Get(), TEXT("UIStrollers")) && !FParse::Param(FCommandLine::Get(), TEXT("UICoaches")) && !FParse::Param(FCommandLine::Get(), TEXT("UICoachUse")) && !FParse::Param(FCommandLine::Get(), TEXT("UISvcDoor")) && !FParse::Param(FCommandLine::Get(), TEXT("UIUpdateSim")) && !FParse::Param(FCommandLine::Get(), TEXT("UIBootShots")) && !FParse::Param(FCommandLine::Get(), TEXT("UIContinueShots")) && !FCString::Stristr(FCommandLine::Get(), TEXT("-UIPlanView=")) && !FParse::Param(FCommandLine::Get(), TEXT("UIRoof")) && !FParse::Param(FCommandLine::Get(), TEXT("UIPillar")) && !FParse::Param(FCommandLine::Get(), TEXT("UINew")) && !FParse::Param(FCommandLine::Get(), TEXT("UITower")) && !FParse::Param(FCommandLine::Get(), TEXT("UIBright")) && !FParse::Param(FCommandLine::Get(), TEXT("UIFire")) && !FParse::Param(FCommandLine::Get(), TEXT("UIMap")) && !FParse::Param(FCommandLine::Get(), TEXT("UIMasts")) && !FParse::Param(FCommandLine::Get(), TEXT("UIWorld")) && !FParse::Param(FCommandLine::Get(), TEXT("UIGround")) && !FParse::Param(FCommandLine::Get(), TEXT("UIAnywhere")) && !FParse::Param(FCommandLine::Get(), TEXT("UIPart1")) && !FParse::Param(FCommandLine::Get(), TEXT("UIPart2")) && !FParse::Param(FCommandLine::Get(), TEXT("UILoading")) && !FParse::Param(FCommandLine::Get(), TEXT("UIOffices")) && !FParse::Param(FCommandLine::Get(), TEXT("UIDevice")) && !FParse::Param(FCommandLine::Get(), TEXT("UIHangars")) && !FParse::Param(FCommandLine::Get(), TEXT("UIFireStation")) && !FParse::Param(FCommandLine::Get(), TEXT("UIDrive")) && !FParse::Param(FCommandLine::Get(), TEXT("UISeason")) && !FParse::Param(FCommandLine::Get(), TEXT("UIWardrobe")) && !FParse::Param(FCommandLine::Get(), TEXT("UIAirfield")) && !FParse::Param(FCommandLine::Get(), TEXT("UIChablais")) && !FParse::Param(FCommandLine::Get(), TEXT("UIPuddles")) && !FParse::Param(FCommandLine::Get(), TEXT("UIBody")) && !FParse::Param(FCommandLine::Get(), TEXT("UIRun")) && !FParse::Param(FCommandLine::Get(), TEXT("UIDrone")) && !FParse::Param(FCommandLine::Get(), TEXT("UITitle")) && !FParse::Param(FCommandLine::Get(), TEXT("UIMapCheck")) && !FParse::Param(FCommandLine::Get(), TEXT("UIEscRide")) && !FParse::Param(FCommandLine::Get(), TEXT("UIEscShots")) && !FParse::Param(FCommandLine::Get(), TEXT("UIJetwayTest")) && !FParse::Param(FCommandLine::Get(), TEXT("UIJetwayBeacons")) && !FParse::Param(FCommandLine::Get(), TEXT("UIJetwayViews")) && !FParse::Param(FCommandLine::Get(), TEXT("UINewGateJetways")) && !FParse::Param(FCommandLine::Get(), TEXT("UIJetwayVideo")) && !FParse::Param(FCommandLine::Get(), TEXT("UIFGToggle")) && !FParse::Param(FCommandLine::Get(), TEXT("UIHmi")) && !FParse::Param(FCommandLine::Get(), TEXT("UITablet")) && !FParse::Param(FCommandLine::Get(), TEXT("UICctv")) && !FParse::Param(FCommandLine::Get(), TEXT("UIMapTrace")) && !FCString::Stristr(FCommandLine::Get(), TEXT("-UITitleRender=")) && !FCString::Stristr(FCommandLine::Get(), TEXT("-UIBoxProbe=")) && !FParse::Param(FCommandLine::Get(), TEXT("UIHmiVideo")) && !FParse::Param(FCommandLine::Get(), TEXT("UIJetwayRide")) && !FParse::Param(FCommandLine::Get(), TEXT("UIConduct")) && !FParse::Param(FCommandLine::Get(), TEXT("UITalk")) && !FParse::Param(FCommandLine::Get(), TEXT("UIHaze")) && !FParse::Param(FCommandLine::Get(), TEXT("UIDockTypes")) && !FParse::Param(FCommandLine::Get(), TEXT("UIDecals")) && !FParse::Param(FCommandLine::Get(), TEXT("UITwyLights")) && !FParse::Param(FCommandLine::Get(), TEXT("UIGroundQ")) && !FParse::Param(FCommandLine::Get(), TEXT("UIWeatherGround")) && !FParse::Param(FCommandLine::Get(), TEXT("UIFlares")) && !FParse::Param(FCommandLine::Get(), TEXT("UIAdverts")) && !FParse::Param(FCommandLine::Get(), TEXT("UIPerfWalk")) && !FParse::Param(FCommandLine::Get(), TEXT("UICoachWalk")) && !FParse::Param(FCommandLine::Get(), TEXT("UIFullWalk")) && !FParse::Param(FCommandLine::Get(), TEXT("UIPerfStand")) && !FParse::Param(FCommandLine::Get(), TEXT("UISettingsShot")) && !FParse::Param(FCommandLine::Get(), TEXT("UIHallWalk")) && !FParse::Param(FCommandLine::Get(), TEXT("UIGender")) && !FParse::Param(FCommandLine::Get(), TEXT("UINewGame")) && !FParse::Param(FCommandLine::Get(), TEXT("UIGate")) && !FParse::Param(FCommandLine::Get(), TEXT("UIClouds")) && !FParse::Param(FCommandLine::Get(), TEXT("UIHose")) && !FParse::Param(FCommandLine::Get(), TEXT("UISit")) && !FParse::Param(FCommandLine::Get(), TEXT("UISpeed")) && !FParse::Param(FCommandLine::Get(), TEXT("UIPanels")) && !FParse::Param(FCommandLine::Get(), TEXT("UIPanelUse")) && !FParse::Param(FCommandLine::Get(), TEXT("UIRoad")) && !FParse::Param(FCommandLine::Get(), TEXT("UIKiosk")) && !FParse::Param(FCommandLine::Get(), TEXT("UIRoadAirport")) && !(FParse::Param(FCommandLine::Get(), TEXT("UIPeople")) || FCString::Stristr(FCommandLine::Get(), TEXT("-UIPeople=")) != nullptr) && ShotClock >= (bOverview ? 92.f : bLounge ? 80.f : bDoor ? 62.f : bSite ? 62.f : bShort ? 78.f : bHall ? 103.f : 52.f)) ADP_SHOT_EXIT();
	}
	// the announcements, one at a time: the gong, then the words for ten seconds
	// the announcements: the chime, then the announcer; how loud they are follows where you are
	HeardGain = FMath::FInterpTo(HeardGain, ZoneGain(), Dt, 2.f);
	// the indoor lighting blends in through the doors
	IndoorWeight = FMath::FInterpTo(IndoorWeight, ZoneKind().IsEmpty() ? 0.f : 1.f, Dt, 1.5f);
	if (Indoor) Indoor->BlendWeight = IndoorWeight;
	for (UAudioComponent* A : {VoiceOut.Get(), GongOut.Get()})
		if (A) { A->SetVolumeMultiplier(FMath::Max(0.001f, CallGain())); A->SetLowPassFilterEnabled(true); A->SetLowPassFilterFrequency(ZoneMuffle()); }
	UpdatePaSpeakers(FMath::Max(Dt, 0.0001f));   // the real loudspeakers in 3D (Announcements.cpp)
	if ((CallsClock += Dt) >= 1.f) { CallsClock = 0; RunCalls(); }
	if (SpeakIn > 0 && (SpeakIn -= Dt) <= 0) Speak(CallText);
	if (MakingFor > 0) MakingFor -= Dt;
	if (CaptionTime > 0) CaptionTime -= Dt;
	// only in the 3D view: while the menus are open the calls wait (and old ones are dropped)
	else if (Calls.Num() && bGame) Calls.RemoveAt(0);   // in the menus: read on the Overview instead, never played later
	else if (Calls.Num() && MakingFor <= 0)
	{
		CallText = Calls[0].Key; CallKind = Calls[0].Value; Calls.RemoveAt(0);
		// (owner 2026-11-29) Chatterbox's announcer: made first, then the chime and her words together through the speakers
		// (owner 2026-12-01: Chatterbox for every voice) made ahead in Announce; Speak shows it as text only if Chatterbox can't
		MakingFor = 60.f; Speak(CallText);
	}
	if (Dt > 0) FpsSmooth = FMath::Lerp(FpsSmooth, 1.f / Dt, 0.05f);
	const APawn* P = GetOwningPawn();
	if (P && HoloMap.IsValid())
	{
		const FVector L = P->GetActorLocation();
		const float Feet = (L.Z - P->GetSimpleCollisionHalfHeight()) / 100.f;
		HoloMap->SetPlayer(FVector(L.X / 100.f, Feet, -L.Y / 100.f), P->GetControlRotation().Yaw);
		if (Compass.IsValid()) { if (!Compass->Map.IsValid()) Compass->Map = HoloMap; Compass->Invalidate(EInvalidateWidgetReason::Paint); }   // (the compass strip over the map)
	}
}

// -UIShot: the terminal, the tower, the hangars, the offices and the fire stations
void AADPHUD::TickShotsBuildings(float Dt, const float Before, float& ShotClock)
{
		// -UIPillar: the tree columns' stone up close, in daylight: a trunk at eye level, a trunk up to its arms, one
		// outside at the kerb
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPillar")))
		{
			APlayerController* PC = GetOwningPlayerController();
			auto Look = [PC](float Pitch) { if (PC) PC->SetControlRotation(FRotator(Pitch, PC->GetControlRotation().Yaw, 0)); };
			if (Before < 44.f && ShotClock >= 44.f) { ASunClock::HourOverride = 12.f; ASunClock::Theme = 1; ASunClock::Refresh(); }
			if (Before < 46.f && ShotClock >= 46.f) { GoTo(FVector(75.f, 0.f, 9.5f), FVector(75.f, 1.6f, 6.f)); Look(0.f); }
			if (Before < 54.f && ShotClock >= 54.f) FScreenshotRequest::RequestScreenshot(TEXT("PillarClose"), false, false);
			if (Before < 55.f && ShotClock >= 55.f) { GoTo(FVector(68.f, 0.f, 12.f), FVector(75.f, 8.f, 6.f)); Look(30.f); }
			if (Before < 63.f && ShotClock >= 63.f) FScreenshotRequest::RequestScreenshot(TEXT("PillarUp"), false, false);
			if (Before < 64.f && ShotClock >= 64.f) { GoTo(FVector(50.f, 0.f, -14.f), FVector(56.f, 4.f, -9.f)); Look(20.f); }
			if (Before < 72.f && ShotClock >= 72.f) FScreenshotRequest::RequestScreenshot(TEXT("PillarKerb"), false, false);
			if (Before < 75.f && ShotClock >= 75.f) ADP_SHOT_EXIT();
		}
		// -UIRoof: the wave roof from outside in daylight: under its edge at the kerb, from across the road, from behind
		if (FParse::Param(FCommandLine::Get(), TEXT("UIRoof")))
		{
			APlayerController* PC = GetOwningPlayerController();
			auto Look = [PC](float Pitch) { if (PC) PC->SetControlRotation(FRotator(Pitch, PC->GetControlRotation().Yaw, 0)); };
			if (Before < 44.f && ShotClock >= 44.f) { ASunClock::HourOverride = 12.f; ASunClock::Theme = 1; ASunClock::Refresh(); }
			if (Before < 46.f && ShotClock >= 46.f) { GoTo(FVector(60.f, 0.f, -16.f), FVector(75.f, 14.f, 0.f)); Look(32.f); }
			if (Before < 54.f && ShotClock >= 54.f) FScreenshotRequest::RequestScreenshot(TEXT("RoofKerb"), false, false);
			if (Before < 55.f && ShotClock >= 55.f) { GoTo(FVector(75.f, 0.f, -55.f), FVector(75.f, 12.f, 0.f)); Look(14.f); }
			if (Before < 63.f && ShotClock >= 63.f) FScreenshotRequest::RequestScreenshot(TEXT("RoofAcross"), false, false);
			if (Before < 64.f && ShotClock >= 64.f) { GoTo(FVector(30.f, 0.f, -30.f), FVector(90.f, 12.f, 10.f)); Look(16.f); }
			if (Before < 72.f && ShotClock >= 72.f) FScreenshotRequest::RequestScreenshot(TEXT("RoofSide"), false, false);
			if (Before < 73.f && ShotClock >= 73.f) { GoTo(FVector(70.f, 0.f, -16.f), FVector(80.f, 0.f, -8.f)); Look(-28.f); }
			if (Before < 80.f && ShotClock >= 80.f) FScreenshotRequest::RequestScreenshot(TEXT("KerbPaving"), false, false);
			if (Before < 81.f && ShotClock >= 81.f) { GoTo(FVector(72.f, 0.f, -18.5f), FVector(76.f, 0.f, -21.f)); Look(-35.f); }
			if (Before < 88.f && ShotClock >= 88.f) FScreenshotRequest::RequestScreenshot(TEXT("CurbRoad"), false, false);
			if (Before < 90.f && ShotClock >= 90.f) ADP_SHOT_EXIT();
		}
		// -UINew: the grass on the airfield near and far, then the 3D viewer following a made-up flight off the south coast
		if (FParse::Param(FCommandLine::Get(), TEXT("UINew")))
		{
			APlayerController* PC = GetOwningPlayerController();
			auto Look = [PC](float Pitch) { if (PC) PC->SetControlRotation(FRotator(Pitch, PC->GetControlRotation().Yaw, 0)); };
			if (Before < 44.f && ShotClock >= 44.f) { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Theme = 1; ASunClock::Refresh(); }
			if (Before < 46.f && ShotClock >= 46.f) { GoTo(FVector(-200.f, 0.f, 150.f), FVector(-180.f, 0.f, 200.f)); Look(-12.f); }
			if (Before < 60.f && ShotClock >= 60.f) FScreenshotRequest::RequestScreenshot(TEXT("GrassNear"), false, false);
			if (Before < 61.f && ShotClock >= 61.f) Look(-1.f);
			if (Before < 66.f && ShotClock >= 66.f) FScreenshotRequest::RequestScreenshot(TEXT("GrassFar"), false, false);
			if (Before < 67.f && ShotClock >= 67.f) OpenViewer();
			if (bViewer && ShotClock >= 67.f && ShotClock < 84.f)
			{
				static double T0 = FPlatformTime::Seconds();
				const double T = FPlatformTime::Seconds() - T0;
				OnViewerFlight(FString::Printf(TEXT("{\"me\":{\"id\":\"T1\",\"callsign\":\"ADP 214\",\"airline\":\"Airport Dynasty\",\"type\":\"A320\",\"reg\":\"OY-ADP\",\"from\":\"BIMS\",\"fromName\":\"Myrdalssandur\",\"to\":\"EKCH\",\"toName\":\"Copenhagen\",\"phase\":\"Climb\",\"pax\":152,\"paxMax\":180,\"lat\":%.6f,\"lon\":%.6f,\"altM\":%.1f,\"hdg\":120,\"gs\":290,\"vs\":1800,\"onGround\":false}}"),
					63.40 - T * 0.0004, -18.60 + T * 0.0009, 1500.0 + T * 9.0));
			}
			if (Before < 80.f && ShotClock >= 80.f) FScreenshotRequest::RequestScreenshot(TEXT("Viewer"), true, false);
			if (Before < 84.f && ShotClock >= 84.f) CloseViewer();
			if (Before < 90.f && ShotClock >= 90.f) ADP_SHOT_EXIT();
		}
		// -UIMap: the full-screen map from inside the tower's cab, a jetway and the car rental centre (and small, in the cab)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIMap")))
		{
			auto Open = [this]() { if (HoloMap.IsValid() && !HoloMap->IsFull()) ToggleMap(); };
			if (Before < 44.f && ShotClock >= 44.f) { if (bGame) ToggleGame(); GoTowerCab(); }
			if (Before < 48.f && ShotClock >= 48.f) FScreenshotRequest::RequestScreenshot(TEXT("Map_TowerSmall"), true, false);
			if (Before < 49.f && ShotClock >= 49.f) Open();
			if (Before < 51.f && ShotClock >= 51.f) FScreenshotRequest::RequestScreenshot(TEXT("Map_Tower"), true, false);
			if (Before < 52.f && ShotClock >= 52.f) GoTo(FVector(191.f, 6.f, 88.f), FVector(191.f, 6.f, 100.f));
			if (Before < 55.f && ShotClock >= 55.f) Open();
			if (Before < 57.f && ShotClock >= 57.f) FScreenshotRequest::RequestScreenshot(TEXT("Map_Jetway"), true, false);
			if (Before < 58.f && ShotClock >= 58.f) GoTo(FVector(240.f, 0.f, 20.f), FVector(250.f, 0.f, 20.f));
			if (Before < 61.f && ShotClock >= 61.f) Open();
			if (Before < 63.f && ShotClock >= 63.f) FScreenshotRequest::RequestScreenshot(TEXT("Map_Rental"), true, false);
			// the hangars: the corner map at hangar H1, then the full map zoomed out to the whole airport
			if (Before < 64.f && ShotClock >= 64.f && HangarAt.Num()) { if (HoloMap.IsValid() && HoloMap->IsFull()) ToggleMap(); GoHangar(0); }
			if (Before < 70.f && ShotClock >= 70.f) FScreenshotRequest::RequestScreenshot(TEXT("Map_HangarSmall"), true, false);
			if (Before < 71.f && ShotClock >= 71.f) { Open(); if (HoloMap.IsValid()) HoloMap->ShowAll(); }
			if (Before < 73.f && ShotClock >= 73.f) FScreenshotRequest::RequestScreenshot(TEXT("Map_AllHangars"), true, false);
			if (Before < 76.f && ShotClock >= 76.f) ADP_SHOT_EXIT();
		}
		// -UIFire: the lounge's fireplace, its fire burning (two pictures a moment apart)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIFire")))
		{
			if (Before < 44.f && ShotClock >= 44.f) { if (bGame) ToggleGame(); OpenLounge(); }
			if (Before < 48.f && ShotClock >= 48.f && Lounge && Lounge->FireLights.Num())
				if (APawn* Me = GetOwningPawn())
				{
					const FVector Out = (Lounge->FireLights[0]->GetComponentLocation() - Lounge->FireWorld).GetSafeNormal2D();
					const FVector Eye = Lounge->FireWorld + Out * 380.f + FVector(0, 0, 60.f);
					Me->TeleportTo(Eye, FRotator::ZeroRotator);
					if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation((Lounge->FireWorld + FVector(0, 0, 45.f) - (Eye + FVector(0, 0, 60.f))).Rotation());
				}
			// a short run of pictures, a fifth of a second apart (made into a moving picture afterwards)
			for (int32 k = 0; k < 16; ++k)
			{
				const float At = 56.f + k * 0.2f;
				if (Before < At && ShotClock >= At) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Fire_%02d"), k), false, false);
			}
			if (Before < 62.f && ShotClock >= 62.f) ADP_SHOT_EXIT();
		}
		// -UIBright: the views the owner found too bright: the tower's door, gate 4, the apron at night, the lounge
		if (FParse::Param(FCommandLine::Get(), TEXT("UIBright")))
		{
			auto Sun = [](float H) { ASunClock::HourOverride = H; ASunClock::Theme = 1; ASunClock::Refresh(); };
			if (Before < 44.f && ShotClock >= 44.f) { if (bGame) ToggleGame(); Sun(12.f); GoTowerFoot(); }
			if (Before < 52.f && ShotClock >= 52.f) FScreenshotRequest::RequestScreenshot(TEXT("Bright_TowerDoor"), false, false);
			if (Before < 53.f && ShotClock >= 53.f) GoGate4();
			if (Before < 60.f && ShotClock >= 60.f) FScreenshotRequest::RequestScreenshot(TEXT("Bright_Gate4"), false, false);
			if (Before < 61.f && ShotClock >= 61.f) { Sun(22.f); GoApron(); }
			if (Before < 71.f && ShotClock >= 71.f) FScreenshotRequest::RequestScreenshot(TEXT("Bright_ApronNight"), false, false);
			if (Before < 72.f && ShotClock >= 72.f) { Sun(12.f); OpenLounge(); }
			if (Before < 82.f && ShotClock >= 82.f) FScreenshotRequest::RequestScreenshot(TEXT("Bright_Lounge"), false, false);
			if (Before < 86.f && ShotClock >= 86.f) ADP_SHOT_EXIT();
		}
		// -UITower: the control tower in pictures: from the apron, at its door, from the balcony and in the cab, at midday
		// and in the golden hour, then the same at cinematic quality in 4K
		if (FParse::Param(FCommandLine::Get(), TEXT("UITower")))
		{
			auto Sun = [](float H) { ASunClock::HourOverride = H; ASunClock::Theme = 1; ASunClock::Refresh(); };
			auto Wide = [this]() { GoTo(FVector(ATowerADC::AtX + 70.f, 0.f, ATowerADC::AtZ + 45.f), FVector(ATowerADC::AtX, 13.f, ATowerADC::AtZ)); };
			auto Hq = [this](const TCHAR* N) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(TEXT("HighResShot 2")); ADP_LOG(TEXT("TOWERSHOT %s"), N); };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep TourSteps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); Sun(13.f); Wide(); }},
				{53.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Tower_Day_Apron"), false, false); }},
				{54.f, [this]() { GoTowerFoot(); }},
				{61.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Tower_Day_Door"), false, false); }},
				{62.f, [this]() { GoTowerBalcony(); }},
				{69.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Tower_Day_Balcony"), false, false); }},
				{70.f, [this]() { GoTowerCab(); }},
				{77.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Tower_Day_Cab"), false, false); }},
				{78.f, [&]() { Sun(15.7f); Wide(); }},
				{87.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Tower_Golden_Apron"), false, false); }},
				{88.f, [this]() { GoTowerFoot(); }},
				{95.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Tower_Golden_Door"), false, false); }},
				{96.f, [this]() { GoTowerBalcony(); }},
				{103.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Tower_Golden_Balcony"), false, false); }},
				{104.f, [this]() { GoTowerCab(); }},
				{111.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Tower_Golden_Cab"), false, false); }},
				// cinematic quality, 4K
				{112.f, [&]() { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(TEXT("scalability 4")); Sun(13.f); Wide(); }},
				{124.f, [&]() { Hq(TEXT("Tower_HQ_Day_Apron")); }},
				{126.f, [this]() { GoTowerBalcony(); }},
				{134.f, [&]() { Hq(TEXT("Tower_HQ_Day_Balcony")); }},
				{136.f, [&]() { Sun(15.7f); Wide(); }},
				{146.f, [&]() { Hq(TEXT("Tower_HQ_Golden_Apron")); }},
				{148.f, [this]() { GoTowerCab(); }},
				{156.f, [&]() { Hq(TEXT("Tower_HQ_Golden_Cab")); }},
				{162.f, []() { ADP_SHOT_EXIT(); }},
			};
			// -UITowerHQ: only the cinematic 4K pictures (started at once)
			const bool bHqOnly = FParse::Param(FCommandLine::Get(), TEXT("UITowerHQ"));
			const float Off = bHqOnly ? 68.f : 0.f;
			for (const FStep& St : TourSteps)
				if ((!bHqOnly || St.At >= 112.f) && Before < St.At - Off && ShotClock >= St.At - Off) St.Do();
			if (bHqOnly && Before < 44.f && ShotClock >= 44.f && bGame) ToggleGame();
		}
		// -UIHangars: the hangars in pictures: outside the first two (their doors open and shut, the light masts at their
		// corners), inside the first (looking out), its crew lounge; then at dusk outside and inside with the lamps lit
		if (FParse::Param(FCommandLine::Get(), TEXT("UIHangars")) && HangarAt.Num())
		{
			auto Sun = [](float H) { ASunClock::HourOverride = H; ASunClock::Theme = 1; ASunClock::Refresh(); };
			const int32 Two = FMath::Min(1, HangarAt.Num() - 1);
			// (twice the window's size, as the game draws it: no interface, no filter; -ShotScale=N for another factor)
			auto Shot = [this](const TCHAR* Name) { int32 K = 2; FParse::Value(FCommandLine::Get(), TEXT("ShotScale="), K); if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot %d filename=%s"), FMath::Clamp(K, 1, 4), Name)); };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep HangarSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); Sun(13.f); GoHangar(0); if (APlayerController* P = GetOwningPlayerController()) P->ConsoleCommand(TEXT("r.HighResScreenshotDelay 12")); }},
				{58.f, [&]() { Shot(TEXT("Hangar_Day_Outside1")); }},
				// (the ground's layers at a few airfield spots: every surface straight down, its height in plan metres)
				{58.5f, [&]() { for (const FVector2D& Pt : { FVector2D(-280, 1150), FVector2D(-280, 1086), FVector2D(-530, 990), FVector2D(0, 906), FVector2D(800, 906), FVector2D(800, 700) }) {
					TArray<FHitResult> Hits; FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPLayers), true); const FVector Top = FTerminalPlan::ToWorld(Pt.X, 300.f, Pt.Y), Bot = FTerminalPlan::ToWorld(Pt.X, -30.f, Pt.Y);
					FHitResult H; FVector From = Top; FString L;
					for (int32 n = 0; n < 6 && GetWorld()->LineTraceSingleByChannel(H, From, Bot, ECC_Visibility, Q); ++n) { L += FString::Printf(TEXT(" | %s %.2f m"), H.GetActor() ? *H.GetActor()->GetClass()->GetName() : TEXT("-"), H.ImpactPoint.Z / 100.f); Q.AddIgnoredComponent(H.GetComponent()); From = H.ImpactPoint + FVector(0, 0, 1.f); }
					ADP_LOG(TEXT("Ground layers at plan (%.0f, %.0f):%s"), Pt.X, Pt.Y, *L); } }},
				// (what lies under you in front of the hangar: the first thing straight down, its part and material, in the log)
				{59.f, [&]() { if (APawn* P = GetOwningPawn()) { FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPGround), true, P); TArray<FHitResult> Hits;
					const FVector At = P->GetActorLocation(); GetWorld()->LineTraceMultiByChannel(Hits, At + FVector(0, 0, 50.f), At - FVector(0, 0, 3000.f), ECC_Visibility, Q);
					for (const FHitResult& H : Hits) ADP_LOG(TEXT("Under the hangar apron spot: %s / %s, material %s, %.1f cm below the feet"), H.GetActor() ? *H.GetActor()->GetName() : TEXT("-"), H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("-"),
						H.GetComponent() && Cast<UPrimitiveComponent>(H.GetComponent())->GetMaterial(0) ? *Cast<UPrimitiveComponent>(H.GetComponent())->GetMaterial(0)->GetName() : TEXT("-"), (At.Z - P->GetSimpleCollisionHalfHeight() - H.ImpactPoint.Z)); } }},
				{60.f, [&]() { GoHangar(Two); }},
				{68.f, [&]() { Shot(TEXT("Hangar_Day_Outside2")); }},
				{70.f, [&]() { GoHangar(0, 1); }},
				{78.f, [&]() { Shot(TEXT("Hangar_Day_Inside")); }},
				{80.f, [&]() { GoHangar(0, 2); }},
				{88.f, [&]() { Shot(TEXT("Hangar_Day_Lounge")); }},
				{90.f, [&]() { Sun(17.6f); GoHangar(0); }},
				{100.f, [&]() { Shot(TEXT("Hangar_Dusk_Outside")); }},
				{102.f, [&]() { GoHangar(0, 1); }},
				{110.f, [&]() { Shot(TEXT("Hangar_Dusk_Inside")); }},
				{114.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : HangarSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIMasts: the apron light masts in pictures: the row from the apron, a mast's foot and its head, by day and at night
		if (FParse::Param(FCommandLine::Get(), TEXT("UIMasts")))
		{
			auto Sun = [](float H) { ASunClock::HourOverride = H; ASunClock::Theme = 1; ASunClock::Refresh(); };
			const float MX = 38.71f, MZ = 90.f;      // mast 3, beside jetway 2
			auto Row = [this]() { GoTo(FVector(150.f, 8.f, 150.f), FVector(60.f, 12.f, 90.f)); };
			auto Foot = [this, MX, MZ]() { GoTo(FVector(MX + 6.f, 1.7f, MZ + 7.f), FVector(MX, 1.2f, MZ)); };
			auto Head = [this, MX, MZ]() { GoTo(FVector(MX + 14.f, 24.f, MZ + 16.f), FVector(MX, 29.f, MZ)); };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep MastSteps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); Sun(13.f); Row(); }},
				{53.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Masts_Day_Row"), false, false); }},
				{54.f, [&]() { Foot(); }},
				{61.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Masts_Day_Foot"), false, false); }},
				{62.f, [&]() { Head(); }},
				{69.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Masts_Day_Head"), false, false); }},
				{70.f, [&]() { Sun(22.5f); Row(); }},
				{80.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Masts_Night_Row"), false, false); }},
				{81.f, [&]() { Head(); }},
				{88.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Masts_Night_Head"), false, false); }},
				{89.f, [&]() { Foot(); }},
				{96.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Masts_Night_Foot"), false, false); }},
				{100.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : MastSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIOffices: the old office's things in Office 1 (yours) and Office 3, the operations room's and the Academy's
		// (on Floor 2 since 2026-11-21: Offices.cpp; plan metres, the eye's floor at F2Y)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIOffices")))
		{
			struct FStep { float At; TFunction<void()> Do; };
			const float Y = Plan.F2Y;
			const FStep OSteps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Refresh(); GoTo(FVector(120.5f, Y, 10.5f), FVector(124.f, Y + 1.2f, 3.f)); }},
				{52.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Office1_FromDoor"), false, false); }},
				{53.f, [&]() { GoTo(FVector(130.f, Y, 7.5f), FVector(124.f, Y + 0.6f, 2.f)); }},
				{60.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Office1_Side"), false, false); }},
				{61.f, [&]() { GoTo(FVector(124.f, Y, 7.f), FVector(124.f, Y + 0.9f, 1.6f)); }},
				{68.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Office1_Desk"), false, false); }},
				{69.f, [&]() { GoTo(FVector(141.f, Y, 10.5f), FVector(143.2f, Y + 1.2f, 3.f)); }},
				{76.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Office3_FromDoor"), false, false); }},
				// from the chair's side: the drawers, the monitor and the laptop facing you
				{77.f, [&]() { GoTo(FVector(124.f, Y, 0.6f), FVector(124.f, Y + 0.8f, 2.5f)); }},
				{84.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Office1_Chair"), false, false); }},
				{85.f, [&]() { GoTo(FVector(126.f, Y, 11.f), FVector(120.f, Y + 1.f, 19.f)); }},
				{92.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Ops_FromDoor"), false, false); }},
				{93.f, [&]() { GoTo(FVector(140.f, Y, 11.f), FVector(152.f, Y + 1.2f, 22.f)); }},
				{100.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Academy_FromDoor"), false, false); }},
				{101.f, [&]() { GoTo(FVector(143.f, Y, 27.f), FVector(152.f, Y + 0.8f, 20.f)); }},
				{108.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Academy_Desks"), false, false); }},
				// your pet asleep in its bed, the bowls and the football
				{109.f, [&]() { GoTo(FVector(126.f, Y, 7.5f), FVector(124.f, Y + 0.15f, 5.f)); }},
				{116.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Office1_Pet"), false, false); }},
				// the operations desk and its monitor (the one for this window's shape), from the chair
				{117.f, [&]() { GoTo(FVector(122.3f, Y, 19.8f), FVector(120.f, Y + 1.05f, 19.f)); }},
				{124.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Ops_Desk"), false, false); }},
				{126.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : OSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIDevice: your phone taken up off your office's desk (on its way, its apps open), put down; the operations
		// room's computer (its desktop and taskbar), put away
		if (FParse::Param(FCommandLine::Get(), TEXT("UIDevice")))
		{
			struct FStep { float At; TFunction<void()> Do; };
			const FStep DSteps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Refresh(); GoTo(FVector(123.58f, Plan.F2Y, 0.6f), FVector(123.58f, Plan.F2Y + 0.8f, 1.55f)); }},   // (your desk on Floor 2 since 2026-11-21)
				{50.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_PhoneOnDesk"), false, false); }},
				{51.f, [&]() { PickPhoneNear(FTerminalPlan::ToWorld(123.58f, Plan.F2Y + 0.8f, 1.55f)); }},
				{51.35f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_PhoneLifting"), true, false); }},
				{55.5f, [&]() { if (GameBox.IsValid()) GameBox->SetVisibility(EVisibility::Collapsed); }},   // (the 3D phone and your hand alone: no career in a test run, so the page has no phone)
				{56.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_PhoneHeld"), true, false); }},
				{57.f, [&]() { if (GameBox.IsValid()) GameBox->SetVisibility(EVisibility::Visible); }},
				{58.f, [&]() { PhoneSide(1); }},
				{58.6f, [&]() { PhoneSide(1); }},
				{58.7f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_PhoneSidePress"), true, false); }},
				{60.f, [&]() { PhoneWheelDown(); }},
				{62.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_PhoneOpen"), true, false); }},
				{63.f, [&]() { PutDeviceAway(); }},
				{63.5f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_PhoneLowering"), true, false); }},
				{66.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_PhoneBack"), false, false); }},
				{67.f, [&]() { GoTo(FVector(122.f, Plan.F2Y + 0.4f, 20.3f), FVector(120.f, Plan.F2Y + 1.0f, 19.f)); }},
				{72.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_OpsDesk"), true, false); }},
				{72.2f, [&]() { for (TActorIterator<AOpsMonitors> It(GetWorld()); It; ++It) It->Describe(); }},
				{86.2f, [&]() { for (TActorIterator<AOpsMonitors> It(GetWorld()); It; ++It) It->Describe(); }},
				{73.f, [&]() { OpenDevice(TEXT("ops")); }},
				{82.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_OpsComputer"), true, false); }},
				{83.f, [&]() { PutDeviceAway(); }},
				{86.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_OpsBack"), false, false); }},
				{86.5f, [&]() { GoTo(FVector(116.25f, -0.1f, 28.f), FVector(115.3f, 1.13f, 28.f)); }},
				{87.5f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Device_OpsScreenClose"), false, false); }},
				{90.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : DSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIFireStation: the fire station in pictures, at twice the window's size as the game draws it: straight on, from the
		// side, inside by the trucks; at dusk outside; then the full map zoomed out with it on
		if (FParse::Param(FCommandLine::Get(), TEXT("UIFireStation")))
		{
			// (the forecourt faces north, to the taxiway: in the low winter sun it stands in its own shadow; a June evening, the sun
			// in the west-north-west, lights it)
			auto Sun = [](float H, int32 Day = -1) { ASunClock::DayOverride = Day; ASunClock::HourOverride = H; ASunClock::Theme = 1; ASunClock::Refresh(); };
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep FSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); Sun(21.f, 172); GoFireStation(0); if (APlayerController* P = GetOwningPlayerController()) P->ConsoleCommand(TEXT("r.HighResScreenshotDelay 12")); }},
				{58.f, [&]() { Shot(TEXT("Fire_Day_Front")); }},
				{60.f, [&]() { GoFireStation(1); }},
				{68.f, [&]() { Shot(TEXT("Fire_Day_Side")); }},
				{70.f, [&]() { GoFireStation(2); }},
				{78.f, [&]() { Shot(TEXT("Fire_Inside_Trucks")); }},
				{79.f, [&]() { GoFireStation(3); }},
				{86.f, [&]() { Shot(TEXT("Fire_Hose")); }},
				{87.f, [&]() { GoFireStation(4); if (APlayerController* P = GetOwningPlayerController()) P->SetControlRotation(FRotator(-70.f, P->GetControlRotation().Yaw, 0)); }},   // looking right down at your body
				{93.f, [&]() { Shot(TEXT("Body_LookDown")); }},
				{94.f, [&]() { Sun(17.6f); GoFireStation(0); }},
				{104.f, [&]() { Shot(TEXT("Fire_Dusk_Front")); }},
				{106.f, [&]() { Sun(21.f, 172); if (HoloMap.IsValid() && !HoloMap->IsFull()) ToggleMap(); if (HoloMap.IsValid()) HoloMap->ShowAll(); }},
				{109.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Fire_Map"), true, false); }},
				{112.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : FSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
}

// -UIShot: the people, the airfield, its ground, lights and weather
void AADPHUD::TickShotsGround(float Dt, const float Before, float& ShotClock)
{
		// -UIPeople[=MH_016_passenger,MH_024_passenger,...] (without a list: the first two): each MetaHuman person named
		// (Content/People/Built) stands before you in the lit fire station hall, facing you: a full-length picture, then
		// their face close up (the view narrowed to 30 degrees, 1.2 m off, the camera turned to their own eyes' height);
		// People_<name>_Body and _Face, ten seconds a person, then the game closes
		if ((FParse::Param(FCommandLine::Get(), TEXT("UIPeople")) || FCString::Stristr(FCommandLine::Get(), TEXT("-UIPeople=")) != nullptr))
		{
			auto Shot = [this](const FString& Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), *Name)); };
			static TArray<FString> Who; static TWeakObjectPtr<AActor> Stand; static FVector Eye0, Pawn0; static FRotator Look0;
			const float T0 = 46.f, Step = 10.f;
			if (Before < 40.f && ShotClock >= 40.f)
			{
				if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Theme = 1; ASunClock::Refresh(); GoFireStation(2);
				FString List; if (!FParse::Value(FCommandLine::Get(), TEXT("UIPeople="), List, false) || List.IsEmpty()) List = TEXT("MH_000_passenger,MH_001_passenger");
				List.ParseIntoArray(Who, TEXT(","), true);
			}
			if (Before < 45.f && ShotClock >= 45.f) if (APlayerController* P = GetOwningPlayerController()) if (P->PlayerCameraManager && GetOwningPawn())
			{ Eye0 = P->PlayerCameraManager->GetCameraLocation(); Look0 = FRotator(0.f, P->PlayerCameraManager->GetCameraRotation().Yaw, 0.f); Pawn0 = GetOwningPawn()->GetActorLocation(); }
			APlayerController* P = GetOwningPlayerController(); APawn* Me = GetOwningPawn();
			for (int32 K = 0; P && Me && K < Who.Num(); ++K)
			{
				const float S = T0 + K * Step;
				auto At = [&](float D) { return Before < S + D && ShotClock >= S + D; };
				if (At(0.f))
				{
					// back where you stood with the plain view; this person 3.4 m before you on the floor, turned to face you
					Me->SetActorLocation(Pawn0); P->SetControlRotation(FRotator(-3.f, Look0.Yaw, 0.f)); AADPWalker::Fov = 90.f;
					UClass* C = LoadClass<AActor>(nullptr, *FString::Printf(TEXT("/Game/People/Built/%s/BP_%s.BP_%s_C"), *Who[K], *Who[K], *Who[K]));
					if (!C) { ADP_WARN(TEXT("UIPeople: %s isn't built"), *Who[K]); continue; }
					FVector Spot = Eye0 + Look0.Vector() * 340.f; Spot.Z = Eye0.Z - 158.f;
					Stand = GetWorld()->SpawnActor<AActor>(C, Spot, FRotator(0.f, Look0.Yaw + 90.f, 0.f));   // (the MetaHuman faces its own right)
					if (Stand.IsValid()) ADP_LOG(TEXT("UIPeople: %s standing"), *Who[K]);
				}
				if (At(4.f)) Shot(FString::Printf(TEXT("People_%s_Body"), *Who[K]));
				if (At(5.f) && Stand.IsValid())
				{
					// up to their face: 1.2 m off, the camera turned to their eyes (the top of them less 12 cm), the view narrowed
					FVector O, E; Stand->GetActorBounds(false, O, E);
					const float EyeZ = O.Z + E.Z - 12.f;
					Me->SetActorLocation(Pawn0 + Look0.Vector() * (340.f - 120.f));
					P->SetControlRotation(FRotator(FMath::RadiansToDegrees(FMath::Atan2(EyeZ - Eye0.Z, 120.f)), Look0.Yaw, 0.f));
					AADPWalker::Fov = 30.f;
				}
				if (At(8.5f)) Shot(FString::Printf(TEXT("People_%s_Face"), *Who[K]));
				if (At(9.5f) && Stand.IsValid()) { Stand->Destroy(); Stand = nullptr; }
			}
			const float End = T0 + Who.Num() * Step + 1.f;
			if (Who.Num() && Before < End && ShotClock >= End) ADP_SHOT_EXIT();
		}
		// -UIWardrobe: in your office at the wardrobe: opened (you stand beside it in what you wear), a picture, closed
		if (FParse::Param(FCommandLine::Get(), TEXT("UIWardrobe")))
		{
			auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(Name, true, false); };   // with the menu
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Theme = 1; ASunClock::Refresh(); GoTo(FVector(124.f, 0.f, 6.2f), FVector(126.f, 1.3f, 9.6f)); }
			if (Before < 46.f && ShotClock >= 46.f) Shot(TEXT("Wardrobe_Closed"));
			if (Before < 47.f && ShotClock >= 47.f)
			{
				AWardrobe* Near = nullptr; float Best = 1e9f;
				const FVector Me = GetOwningPawn() ? GetOwningPawn()->GetActorLocation() : FVector::ZeroVector;
				for (TActorIterator<AWardrobe> It(GetWorld()); It; ++It) { const float D = FVector::Dist(It->GetActorLocation(), Me); if (D < Best) { Best = D; Near = *It; } }
				if (Near) OpenWardrobe(Near); else ADP_WARN(TEXT("UIWardrobe: no wardrobe"));
			}
			if (Before < 51.f && ShotClock >= 51.f) Shot(TEXT("Wardrobe_Open"));
			if (Before < 52.f && ShotClock >= 52.f) WardrobeFromPage(TEXT("category"), TEXT("Hats"));
			if (Before < 55.f && ShotClock >= 55.f) Shot(TEXT("Wardrobe_Face"));
			if (Before < 56.f && ShotClock >= 56.f) WardrobeFromPage(TEXT("category"), TEXT("Shoes"));
			if (Before < 59.f && ShotClock >= 59.f) Shot(TEXT("Wardrobe_Feet"));
			if (Before < 60.f && ShotClock >= 60.f) WardrobeFromPage(TEXT("category"), TEXT("Outfits"));
			if (Before < 63.f && ShotClock >= 63.f) Shot(TEXT("Wardrobe_Outfits"));
			if (Before < 64.f && ShotClock >= 64.f) CloseWardrobe();
			if (Before < 67.f && ShotClock >= 67.f) ADP_SHOT_EXIT();
		}
		// -UIAirfield: the airfield's grade and edges: down the runway from near the 08 end, an edge close up at taxiway A,
		// the runway's end from the grass
		if (FParse::Param(FCommandLine::Get(), TEXT("UIChablais"))) TestChablais(Before, ShotClock);
		if (FParse::Param(FCommandLine::Get(), TEXT("UIAirfield")))
		{
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			const FAirfieldData& F = AAirfield::Shared();
			auto Go = [&](float X, float Y, float LX, float LY, float LH) { GoTo(FVector(X, 0.f, Y), FVector(LX, LH, LY)); };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 14.f; ASunClock::Theme = 1; ASunClock::Refresh(); Go(F.RwyX0 + 260.f, F.RwyY - 70.f, F.RwyX0 + 1400.f, F.RwyY, 1.4f); }
			if (Before < 48.f && ShotClock >= 48.f) Shot(TEXT("Airfield_Runway"));
			if (Before < 49.f && ShotClock >= 49.f) Go(81.f + 40.f, F.AY + 31.5f, 81.f + 60.f, F.AY + 30.f, 0.9f);
			if (Before < 56.f && ShotClock >= 56.f) Shot(TEXT("Airfield_Edge"));
			if (Before < 57.f && ShotClock >= 57.f) Go(F.RwyX0 - 90.f, F.RwyY - 60.f, F.RwyX0 - 40.f, F.RwyY - 20.f, 0.8f);
			if (Before < 64.f && ShotClock >= 64.f) Shot(TEXT("Airfield_End"));
			if (Before < 65.f && ShotClock >= 65.f) { ASunClock::DayOverride = -1; ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < 66.f && ShotClock >= 66.f) ADP_SHOT_EXIT();
		}
		// -UIPuddles (with -RainyDay): the puddles on a rainy day (owner, 2026-11-13): the apron, a taxiway and the runway,
		// each from eye height and from about an aircraft's tail-fin height (12 m) looking gently down with the terminal in
		// view, and one close over a puddle
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPuddles")))
		{
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			const FAirfieldData& F = AAirfield::Shared();
			static TWeakObjectPtr<ACameraActor> PCam;
			// a free camera at a plan point (x, height, y) looking at another
			auto View = [this](float X, float H, float Y, float LX, float LH, float LY)
			{
				APlayerController* PC = GetOwningPlayerController(); if (!PC) return;
				const FVector At = FTerminalPlan::ToWorld(X, H, Y), To = FTerminalPlan::ToWorld(LX, LH, LY);
				if (!PCam.IsValid()) PCam = GetWorld()->SpawnActor<ACameraActor>(At, (To - At).Rotation());
				else PCam->SetActorLocationAndRotation(At, (To - At).Rotation());
				if (PCam.IsValid()) { PCam->GetCameraComponent()->SetConstraintAspectRatio(false); PCam->GetCameraComponent()->SetFieldOfView(60.f); PC->SetViewTarget(PCam.Get()); }
			};
			struct FV { const TCHAR* Name; float X, H, Y, LX, LH, LY; };
			// (plan metres: the terminal's apron APRON-T runs y 82..226 with the stands' noses at y 108-110, taxiway A at
			// y = AY, the runway at RwyY; the terminal lies at y < 82)
			const FV GroundViews[] = {
				{TEXT("Puddles_ApronLow"),    0.f, 1.7f,  165.f, 0.f, 4.f, 60.f},
				{TEXT("Puddles_ApronHigh"),   0.f, 12.f,  185.f, 0.f, 3.f, 95.f},
				{TEXT("Puddles_TaxiwayLow"),  0.f,  1.7f,  F.AY, 300.f, 0.8f, F.AY - 2.f},
				{TEXT("Puddles_TaxiwayHigh"), -60.f, 12.f, F.AY + 45.f, 240.f, 2.f, F.AY - 60.f},
				{TEXT("Puddles_RunwayLow"),   -200.f, 4.0f, F.RwyY - 8.f, 200.f, 2.5f, F.RwyY},
				{TEXT("Puddles_RunwayHigh"),  -260.f, 12.f, F.RwyY + 50.f, 160.f, 0.f, F.RwyY - 90.f},
				{TEXT("Puddles_Close"),       0.f, 1.6f, 160.f, 0.4f, 0.f, 163.f},
				// the runway's touchdown zone (tyre rubber), low and from 12 m; the whole airport from 250 m up
				{TEXT("Ground_Touchdown"),    F.RwyX0 + 520.f, 2.5f, F.RwyY - 10.f, F.RwyX0 + 900.f, 0.5f, F.RwyY},
				{TEXT("Ground_TouchdownHigh"), F.RwyX0 + 380.f, 14.f, F.RwyY - 45.f, F.RwyX0 + 900.f, 0.f, F.RwyY + 5.f},
				// the runway's own wear (to-do 10): skid marks low in the touchdown zone, its end where aircraft turn, a stretch with
				// the paving joints and a patch from above
				{TEXT("Ground_RwySkid"), F.RwyX0 + 560.f, 1.8f, F.RwyY + 7.f, F.RwyX0 + 680.f, 0.f, F.RwyY + 4.f},
				{TEXT("Ground_RwyEnd"), F.RwyX0 + 110.f, 7.f, F.RwyY - 30.f, F.RwyX0 + 15.f, 0.f, F.RwyY},
				{TEXT("Ground_RwyMid"), F.RwyX0 + 1500.f, 30.f, F.RwyY - 45.f, F.RwyX0 + 1720.f, 0.f, F.RwyY},
				{TEXT("Ground_RoadTower"),     -120.f, 30.f, 230.f, -190.f, 0.f, 140.f},
				{TEXT("Ground_RoadFire"),      -1130.f, 45.f, 90.f, -1205.f, 0.f, 200.f},
				{TEXT("Ground_LotFire"),       -1120.f, 22.f, 75.f, -1185.f, 0.f, 30.f},
				{TEXT("Ground_FireTop"),       -1190.f, 190.f, 60.f, -1190.f, 0.f, 59.f},
				{TEXT("Ground_RoadHold"),      -1199.f, 2.2f, 330.f, -1205.f, 0.f, 372.f},
				{TEXT("Ground_StopBars"),      24.f, 2.4f, 111.f, 19.7f, 0.f, 125.f},
				{TEXT("Ground_JetwayHoses"),  29.f, 4.f, 129.f, 23.5f, 2.4f, 122.f},
				{TEXT("Ground_JetwayDoor"),   34.f, 5.f, 141.f, 22.6f, 4.2f, 125.5f},
				{TEXT("Ground_JetwayAircraft"), 52.f, 13.f, 160.f, 20.f, 3.f, 117.f},
								{TEXT("Ground_Designator"),   -2080.f, 25.f, 646.f, -1855.f, 0.f, 646.f},
				{TEXT("Ground_Jetway"),       62.f, 9.f, 132.f, 24.f, 3.f, 104.f},
				{TEXT("Ground_StandNumber"),  101.4f, 9.f, 220.f, 101.4f, 0.f, 192.f},
				{TEXT("Ground_ApronWide"),    115.f, 150.f, 470.f, 115.f, 0.f, 130.f},
				{TEXT("Ground_ApronClose"),   40.f, 14.f, 222.f, 40.f, 0.f, 120.f},
				{TEXT("Ground_Stand"),        112.f, 1.7f, 178.f, 101.f, 0.f, 112.f},
				{TEXT("Ground_Hold"),         81.f, 5.5f, 495.f, 81.f, 0.f, 545.f},
				{TEXT("Ground_Edge"),         520.f, 1.7f, 360.f, 545.f, 0.f, 367.f},
				{TEXT("Ground_EdgeWide"),     480.f, 4.5f, 352.f, 560.f, 0.f, 372.f},
				{TEXT("Ground_Junction"),     160.f, 14.f, 320.f, 81.f, 0.f, 410.f},
				{TEXT("Ground_JunctionHigh"), -60.f, 110.f, 240.f, 81.f, 0.f, 430.f},
				{TEXT("Ground_Overview"),     -350.f, 250.f, 900.f, 150.f, 0.f, 250.f},
				// each stand's own wear (M_StandWear): soot behind the engines, drips at the wheels, a lead-in's tyre streaks
				{TEXT("StandWear_Engines"),   117.f, 2.6f, 162.f, 104.f, 0.f, 141.f},
				{TEXT("StandWear_Wheels"),    92.f, 1.5f, 131.f, 101.f, 0.f, 135.f},
				{TEXT("StandWear_Top"),       128.f, 28.f, 190.f, 101.f, 0.f, 142.f},
				{TEXT("StandWear_Stand5"),    -3.f, 2.4f, 166.f, -18.f, 0.f, 142.f},
				{TEXT("StandWear_LeadIn"),    -18.f, 1.8f, 215.f, -21.f, 0.f, 168.f},
			};
			// (-ShotOnly=<text>: only the views whose name holds it, e.g. -ShotOnly=StandWear)
			FString Only; FParse::Value(FCommandLine::Get(), TEXT("ShotOnly="), Only);
			TArray<FV> Picked; for (const FV& V : GroundViews) if (Only.IsEmpty() || FString(V.Name).Contains(Only)) Picked.Add(V);
			// (-SunsetLight: a low evening sun, early September at 19:20, for the sun on the paving)
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); const bool bLow = FParse::Param(FCommandLine::Get(), TEXT("SunsetLight")); ASunClock::DayOverride = bLow ? 250 : 172; ASunClock::HourOverride = bLow ? 18.6f : 15.f; ASunClock::Theme = 1; ASunClock::Refresh(); }
			for (int32 i = 0; i < Picked.Num(); ++i)
			{
				const float T0 = 41.f + 8.f * i;
				if (Before < T0 && ShotClock >= T0) View(Picked[i].X, Picked[i].H, Picked[i].Y, Picked[i].LX, Picked[i].LH, Picked[i].LY);
				if (Before < T0 + 6.f && ShotClock >= T0 + 6.f) Shot(Picked[i].Name);
			}
			const float TE = 41.f + 8.f * Picked.Num();
			if (Before < TE && ShotClock >= TE) { ASunClock::DayOverride = -1; ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < TE + 1.f && ShotClock >= TE + 1.f) ADP_SHOT_EXIT();
		}
		// -UIMapCheck: on foot at the apron, the small map in its corner (owner, 2026-11-14: "the holographic map is gone")
		if (FParse::Param(FCommandLine::Get(), TEXT("UIMapCheck")))
		{
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 14.f; ASunClock::Refresh(); GoApron(); }
			if (Before < 45.f && ShotClock >= 45.f)
			{
				FScreenshotRequest::RequestScreenshot(TEXT("MapCheck"), true, false);
				ADP_LOG(TEXT("UIMapCheck: game %d hidden %d lounge %d; map box %s, size %s; map %s, size %s"), bGame ? 1 : 0, bHidden ? 1 : 0, bInLounge ? 1 : 0,
					MiniBox.IsValid() ? (MiniBox->GetVisibility().IsVisible() ? TEXT("visible") : TEXT("hidden")) : TEXT("-"), MiniBox.IsValid() ? *MiniBox->GetCachedGeometry().GetLocalSize().ToString() : TEXT("-"),
					HoloMap.IsValid() ? (HoloMap->GetVisibility().IsVisible() ? TEXT("visible") : TEXT("hidden")) : TEXT("-"), HoloMap.IsValid() ? *HoloMap->GetCachedGeometry().GetLocalSize().ToString() : TEXT("-"));
			}
			if (Before < 47.f && ShotClock >= 47.f) ADP_SHOT_EXIT();
		}
		// -UIDecals (to-do 22a): the ground decals from above - a stand's stains, then the runway's touchdown rubber
		if (FParse::Param(FCommandLine::Get(), TEXT("UIDecals")))
		{
			APlayerController* PC = GetOwningPlayerController(); static TWeakObjectPtr<ACameraActor> DCam;
			auto Look = [&](const FVector& Eye, const FVector& At) { if (!PC) return; if (!DCam.IsValid()) DCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation()); if (DCam.IsValid()) { DCam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation()); DCam->GetCameraComponent()->SetConstraintAspectRatio(false); DCam->GetCameraComponent()->SetFieldOfView(60.f); PC->SetViewTarget(DCam.Get()); } };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); }
			FAirfieldData F; if (ShotClock >= 44.f && Before < 62.f) F.Load();
			const FAirfieldData::FStand* St = nullptr; for (const FAirfieldData::FStand& S : F.Stands) if (!S.bCargo) { St = &S; break; }
			if (Before < 45.f && ShotClock >= 45.f && St) { const FVector At = FTerminalPlan::ToWorld(St->X, 0.f, St->Nose - St->Dir * 13.f); Look(At + FVector(1500.f, 900.f, 1400.f), At); }
			if (Before < 48.f && ShotClock >= 48.f) FScreenshotRequest::RequestScreenshot(TEXT("Decals-1-stand"), false, false);
			if (Before < 50.f && ShotClock >= 50.f) { const FVector At = FTerminalPlan::ToWorld(F.RwyX0 + 400.f, 0.f, F.RwyY); Look(At + FVector(-2500.f, 2500.f, 2200.f), At); }
			if (Before < 54.f && ShotClock >= 54.f) FScreenshotRequest::RequestScreenshot(TEXT("Decals-2-touchdown"), false, false);
			if (Before < 57.f && ShotClock >= 57.f) ADP_SHOT_EXIT();
		}
		// -UITwyLights (to-do 40e): the taxiway lights at night - low along taxiway A by the A2 junction, then the A-A1 curve from above
		if (FParse::Param(FCommandLine::Get(), TEXT("UITwyLights")))
		{
			APlayerController* PC = GetOwningPlayerController(); static TWeakObjectPtr<ACameraActor> TCam;
			auto Look = [&](const FVector& Eye, const FVector& At) { if (!PC) return; if (!TCam.IsValid()) TCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation()); if (TCam.IsValid()) { TCam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation()); TCam->GetCameraComponent()->SetConstraintAspectRatio(false); TCam->GetCameraComponent()->SetFieldOfView(60.f); PC->SetViewTarget(TCam.Get()); } };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 23.5f; ASunClock::Refresh(); }
			FAirfieldData F; if (ShotClock >= 44.f && Before < 72.f) F.Load();
			auto G = [&](float X, float Y, float Z) { FVector V = FTerminalPlan::ToWorld(X, 0.f, Y); FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, V + FVector(0, 0, 5000.f), V - FVector(0, 0, 5000.f), ECC_Visibility)) V.Z = H.ImpactPoint.Z; return V + FVector(0, 0, Z * 100.f); };
			if (Before < 45.f && ShotClock >= 45.f) Look(G(-1300.f, F.AY + 9.f, 1.8f), G(-900.f, F.AY, 0.f));
			if (Before < 50.f && ShotClock >= 50.f) FScreenshotRequest::RequestScreenshot(TEXT("TwyLights-1-along-A"), false, false);
			if (Before < 52.f && ShotClock >= 52.f) Look(G(-1800.f, 520.f, 60.f), G(-1880.f, 410.f, 0.f));
			if (Before < 57.f && ShotClock >= 57.f) FScreenshotRequest::RequestScreenshot(TEXT("TwyLights-2-curve"), false, false);
			if (Before < 59.f && ShotClock >= 59.f) { ASunClock::HourOverride = 14.f; ASunClock::Refresh(); Look(G(-1300.f, F.AY + 9.f, 1.8f), G(-900.f, F.AY, 0.f)); }
			if (Before < 66.f && ShotClock >= 66.f) FScreenshotRequest::RequestScreenshot(TEXT("TwyLights-3-day"), false, false);
			if (Before < 69.f && ShotClock >= 69.f) ADP_SHOT_EXIT();
		}
		// -UIGroundQ (to-do 40f): the taxiway's paving close up at each "Airport ground" level, low to ultra
		if (FParse::Param(FCommandLine::Get(), TEXT("UIGroundQ")))
		{
			APlayerController* PC = GetOwningPlayerController(); static TWeakObjectPtr<ACameraActor> QCam;
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 16.f; ASunClock::Refresh(); }
			if (Before < 42.f && ShotClock >= 42.f && PC)
			{
				FAirfieldData F; F.Load();
				FVector At = FTerminalPlan::ToWorld(-1000.f, 0.f, F.AY); FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 5000.f), At - FVector(0, 0, 5000.f), ECC_Visibility)) At.Z = H.ImpactPoint.Z;
				const FVector Eye = At + FVector(-250.f, 120.f, 170.f);
				QCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
				if (QCam.IsValid()) { QCam->GetCameraComponent()->SetConstraintAspectRatio(false); QCam->GetCameraComponent()->SetFieldOfView(60.f); PC->SetViewTarget(QCam.Get()); }
			}
			for (int32 L = 0; L < 4; ++L)
			{
				const float T0 = 44.f + L * 8.f;
				if (Before < T0 && ShotClock >= T0) ADPGroundQuality::Set(L, GetWorld());
				if (Before < T0 + 6.f && ShotClock >= T0 + 6.f) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("GroundQ-%d"), L), false, false);
			}
			if (Before < 78.f && ShotClock >= 78.f) { ADPGroundQuality::Set(2, GetWorld()); ADP_SHOT_EXIT(); }
		}
		// -UIWeatherGround (to-do 44): the ground's weather at 1800x - snow in January (grass whitening, paving ploughed),
		// then a July downpour (the snow melts, the puddles fill); the taxiway's edge and the grass beside it
		if (FParse::Param(FCommandLine::Get(), TEXT("UIWeatherGround")))
		{
			APlayerController* PC = GetOwningPlayerController(); static TWeakObjectPtr<ACameraActor> WCam;
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::Month = 3; ASunClock::DayOverride = 75; ASunClock::HourOverride = 13.f; ASunClock::Theme = 1; ASunClock::Refresh(); }
			if (Before < 42.f && ShotClock >= 42.f && PC)
			{
				FAirfieldData F; F.Load();
				FVector At = FTerminalPlan::ToWorld(-1000.f, 0.f, F.AY + 14.f); FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 5000.f), At - FVector(0, 0, 5000.f), ECC_Visibility)) At.Z = H.ImpactPoint.Z;
				const FVector Eye = At + FVector(-1400.f, 900.f, 650.f);
				WCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
				if (WCam.IsValid()) { WCam->GetCameraComponent()->SetConstraintAspectRatio(false); WCam->GetCameraComponent()->SetFieldOfView(60.f); PC->SetViewTarget(WCam.Get()); }
			}
			auto Note = [this](const TCHAR* Tag) { if (APuddles* Pd = APuddles::Get()) ADP_LOG(TEXT("UIWeatherGround %s: air %.1f C, grass %.1f cm, paving %.2f cm, wetness %.2f"), Tag, Pd->GetAirTemp(), Pd->GetSnowOnGrassCm(), Pd->GetSnowOnPavingCm(), Pd->GetWetness()); };
			if (Before < 45.f && ShotClock >= 45.f) { FScreenshotRequest::RequestScreenshot(TEXT("WeatherGround-0-before"), false, false); Note(TEXT("before")); }
			if (Before < 46.f && ShotClock >= 46.f) { APuddles::WeatherSpeed = 1800.f; ASunClock::Theme = 7; ASunClock::Refresh(); }
			if (Before < 52.f && ShotClock >= 52.f) { FScreenshotRequest::RequestScreenshot(TEXT("WeatherGround-1-snowing"), false, false); Note(TEXT("snowing")); }
			if (Before < 66.f && ShotClock >= 66.f) { FScreenshotRequest::RequestScreenshot(TEXT("WeatherGround-2-deep"), false, false); Note(TEXT("deep")); }
			// the snow stops, the sky clears (the clock back to normal: it lies as it fell) - the day's look of it
			if (Before < 67.f && ShotClock >= 67.f) { APuddles::WeatherSpeed = 1.f; ASunClock::Theme = 1; ASunClock::Refresh(); }
			if (Before < 73.f && ShotClock >= 73.f) { FScreenshotRequest::RequestScreenshot(TEXT("WeatherGround-3-after-snow-sunny"), false, false); Note(TEXT("after snow")); }
			if (Before < 74.f && ShotClock >= 74.f) { APuddles::WeatherSpeed = 1800.f; ASunClock::Month = 7; ASunClock::DayOverride = 200; ASunClock::Theme = 5; ASunClock::Refresh(); }
			if (Before < 88.f && ShotClock >= 88.f) { FScreenshotRequest::RequestScreenshot(TEXT("WeatherGround-4-rain"), false, false); Note(TEXT("downpour")); }
			if (Before < 91.f && ShotClock >= 91.f) { APuddles::WeatherSpeed = 1.f; ADP_SHOT_EXIT(); }
		}
		// -UIFlares: our own lamp flares at night - a light mast from the apron (near and far), then the airport road's lamps
		if (FParse::Param(FCommandLine::Get(), TEXT("UIFlares")))
		{
			APlayerController* PC = GetOwningPlayerController(); static TWeakObjectPtr<ACameraActor> FCam;
			auto Look = [&](const FVector& Eye, const FVector& At) { if (!PC) return; if (!FCam.IsValid()) FCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation()); if (FCam.IsValid()) { FCam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation()); FCam->GetCameraComponent()->SetConstraintAspectRatio(false); FCam->GetCameraComponent()->SetFieldOfView(60.f); PC->SetViewTarget(FCam.Get()); } };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 23.5f; ASunClock::Theme = 0; ASunClock::Refresh(); }
			const TArray<FVector2D>& Sp = ALightMasts::Spots();
			if (Sp.Num())
			{
				const FVector M = FTerminalPlan::ToWorld(Sp[0].X, 0.f, Sp[0].Y) + FVector(0, 0, 2500.f);
				if (Before < 45.f && ShotClock >= 45.f) Look(M + FVector(-6000.f, 3000.f, -2300.f), M);
				if (Before < 50.f && ShotClock >= 50.f) FScreenshotRequest::RequestScreenshot(TEXT("Flares-1-mast"), false, false);
				if (Before < 52.f && ShotClock >= 52.f) Look(M + FVector(-25000.f, 9000.f, -2300.f), M);
				if (Before < 57.f && ShotClock >= 57.f) FScreenshotRequest::RequestScreenshot(TEXT("Flares-2-apron-far"), false, false);
			}
			if (Before < 60.f && ShotClock >= 60.f) ADP_SHOT_EXIT();
		}
		// -UIAdverts (to-do 52): the LED advert screens - five of them from in front at eye height, one mid-wipe
		if (FParse::Param(FCommandLine::Get(), TEXT("UIAdverts")))
		{
			APlayerController* PC = GetOwningPlayerController(); static TWeakObjectPtr<ACameraActor> ACam;
			AAdverts* Ads = nullptr; for (TActorIterator<AAdverts> It(GetWorld()); It; ++It) Ads = *It;
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); }
			static const int32 Pick[] = {0, 2, 4, 5, 8, 14};
			for (int32 k = 0; k < UE_ARRAY_COUNT(Pick) && Ads; ++k)
			{
				const float T0 = 42.f + k * 5.f;
				if (Before < T0 && ShotClock >= T0 && Ads->Faces.IsValidIndex(Pick[k]) && PC)
				{
					const FVector F = Ads->Faces[Pick[k]].Key, Nn = Ads->Faces[Pick[k]].Value;
					FVector Eye = F + Nn * 900.f + FVector::CrossProduct(Nn, FVector::UpVector) * 250.f; Eye.Z = F.Z - 120.f;
					if (!ACam.IsValid()) ACam = GetWorld()->SpawnActor<ACameraActor>(Eye, (F - Eye).Rotation());
					if (ACam.IsValid()) { ACam->SetActorLocationAndRotation(Eye, (F - Eye).Rotation()); ACam->GetCameraComponent()->SetConstraintAspectRatio(false); ACam->GetCameraComponent()->SetFieldOfView(60.f); PC->SetViewTarget(ACam.Get()); }
				}
				if (Before < T0 + 4.f && ShotClock >= T0 + 4.f) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Adverts-%d"), k + 1), false, false);
			}
			if (Before < 75.f && ShotClock >= 75.f) ADP_SHOT_EXIT();
		}
		// -UIDockTypes (to-do 43b): jetway 1 docks in turn to each type (its aircraft relabelled), at 60x: the door points logged
		if (FParse::Param(FCommandLine::Get(), TEXT("UIDockTypes")))
		{
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			static const TCHAR* Types[] = {TEXT("A320"), TEXT("A318"), TEXT("A321"), TEXT("B737-800"), TEXT("B757-200"), TEXT("E190"), TEXT("ATR72")};
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			for (int32 k = 0; k < UE_ARRAY_COUNT(Types) && JR; ++k)
			{
				const float T0 = 45.f + k * 16.f;
				if (Before < T0 && ShotClock >= T0)
				{
					FString Ty; AActor* Plane = JR->AircraftAtStand(0, &Ty);
					if (Plane) { for (FName& N : Plane->Tags) { FString S = N.ToString(); int32 Sl; if (S.FindLastChar(TEXT('/'), Sl)) N = FName(*(S.Left(Sl + 1) + Types[k])); } }
					AJetwayRigs::Speed = 60.f; JR->Undock(0);
				}
				if (Before < T0 + 11.f && ShotClock >= T0 + 11.f) { const bool bOk = JR->Dock(0); ADP_LOG(TEXT("UIDockTypes: %s - dock %s %s"), Types[k], bOk ? TEXT("started") : TEXT("refused:"), *AJetwayRigs::LastNote); }
			}
			if (Before < 165.f && ShotClock >= 165.f) ADP_SHOT_EXIT();
		}
		// -UIHaze (to-do 22b): the heat haze behind a parked A320's APU - pictures from behind its tail, by day
		if (FParse::Param(FCommandLine::Get(), TEXT("UIHaze")))
		{
			APlayerController* PC = GetOwningPlayerController(); static TWeakObjectPtr<ACameraActor> HCam;
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); }
			if (Before < 45.f && ShotClock >= 45.f && PC)
				for (TActorIterator<AActor> It(GetWorld()); It; ++It) if (It->Tags.Num() && It->Tags[0].ToString().EndsWith(TEXT("/A320")))
				{
					const FTransform T = It->GetActorTransform();
					const FVector Tail = T.TransformPosition(FVector(0.f, 3330.f, 520.f)), Eye = T.TransformPosition(FVector(700.f, 5200.f, 380.f));
					HCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (Tail - Eye).Rotation());
					if (HCam.IsValid()) { HCam->GetCameraComponent()->SetConstraintAspectRatio(false); HCam->GetCameraComponent()->SetFieldOfView(40.f); PC->SetViewTarget(HCam.Get()); }
					break;
				}
			if (Before < 50.f && ShotClock >= 50.f) FScreenshotRequest::RequestScreenshot(TEXT("Haze-1"), false, false);
			if (Before < 51.f && ShotClock >= 51.f) FScreenshotRequest::RequestScreenshot(TEXT("Haze-2"), false, false);
			if (Before < 54.f && ShotClock >= 54.f) ADP_SHOT_EXIT();
		}
		// -UITalk: talking to three people in the Grand Hall - Just talk (every question), then asked to work for you
		if (FParse::Param(FCommandLine::Get(), TEXT("UITalk")))
		{
			APlayerController* PC = GetOwningPlayerController(); APawn* Me = GetOwningPawn(); AADPPeople* Pp = AADPPeople::Get(GetWorld());
			static TArray<TWeakObjectPtr<AActor>> Who;
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			if (Before < 43.f && ShotClock >= 43.f && Me && PC && Pp)
			{
				const FVector At = FTerminalPlan::ToWorld(80.f, 0.f, 10.f);
				Me->TeleportTo(At + FVector(0, 0, 100.f), FRotator::ZeroRotator);
				int32 k = 0; for (const TCHAR* N : {TEXT("MH_003_passenger"), TEXT("MH_041_cabin"), TEXT("MH_090_security")})
				{ const FVector P = FTerminalPlan::ToWorld(78.f + k * 2.f, 0.f, 13.f); Who.Add(Pp->Spawn(N, P, (At - P).Rotation().Yaw)); ++k; }
				PC->SetControlRotation((FTerminalPlan::ToWorld(80.f, 0.f, 13.f) - At).Rotation());
			}
			for (int32 k = 0; k < Who.Num() && Pp; ++k)
			{
				const float T0 = 46.f + k * 14.f;
				auto At = [&](float D) { return Before < T0 + D && ShotClock >= T0 + D; };
				if (k == 0 && Before < T0 - 1.5f && ShotClock >= T0 - 1.5f) FScreenshotRequest::RequestScreenshot(TEXT("Talk-outline"), true, false);   // (the outline before talking)
				if (k == 0 && Before < T0 + 0.5f && ShotClock >= T0 + 0.5f) FScreenshotRequest::RequestScreenshot(TEXT("Talk-outline-off"), true, false);   // (and gone while talking)
				if (At(0.f) && Who[k].IsValid()) { Pp->Open(Who[k].Get()); ADP_LOG(TEXT("UITalk: %s - %s"), *Pp->MenuTitle, *Pp->MenuText); Pp->Choose(0); }
				for (int32 q = 0; q < 5; ++q) if (At(1.f + q * 2.f)) { const FString Q = Pp->MenuOptions.IsValidIndex(q) ? Pp->MenuOptions[q] : FString(); Pp->Choose(q); ADP_LOG(TEXT("UITalk:   Q: %s  ->  %s"), *Q, *Pp->MenuText); if (q == 2) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Talk-%d"), k), true, false); Pp->Choose(0); Pp->Choose(0); }
				if (At(12.f)) { Pp->ShowStartForTest(); Pp->Choose(1); ADP_LOG(TEXT("UITalk:   asked to work for you -> %s"), *Pp->MenuText); Pp->Close(); }
			}
			if (Before < 92.f && ShotClock >= 92.f) ADP_SHOT_EXIT();
		}
		// -UIConduct (owner, 2026-11-16: talking to people and an unruly passenger, security, police, the stun gun): in the
		// Grand Hall a passenger shouting; you talk (asked firmly - they won't listen), call security; security can't settle
		// it, the police come, it turns violent - the last warning, "I will use force", the defiant reply, the stun gun,
		// cuffs face down, lifted, escorted out. Every line and moment in the log; a picture every 12 s
		if (FParse::Param(FCommandLine::Get(), TEXT("UIConduct")))
		{
			APlayerController* PC = GetOwningPlayerController(); APawn* Me = GetOwningPawn();
			AADPPeople* Pp = AADPPeople::Get(GetWorld());
			static TWeakObjectPtr<AActor> Pax; static float ShotT = 0.f; static int32 ShotN = 0;
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			if (Before < 43.f && ShotClock >= 43.f && Me && PC && Pp)
			{
				const FVector At = FTerminalPlan::ToWorld(80.f, 0.f, 10.f), Ahead = FTerminalPlan::ToWorld(80.f, 0.f, 14.f);
				Me->TeleportTo(At + FVector(0, 0, 100.f), (Ahead - At).Rotation()); PC->SetControlRotation((Ahead - At).Rotation());
				FString Name = TEXT("MH_016_passenger"); FParse::Value(FCommandLine::Get(), TEXT("ConductPax="), Name);
				Pax = Pp->Spawn(Name, Ahead, (At - Ahead).Rotation().Yaw);
				Pp->MakeUnruly(Pax.Get(), true);
				Pp->ForceCalm = 1; Pp->ForceSecurity = 1; Pp->ForceViolent = 1; Pp->ForceObey = 0;   // (every step of the worst way, for the test)
			}
			if (Before < 46.f && ShotClock >= 46.f && Pp && Pax.IsValid()) { Pp->Open(Pax.Get()); ADP_LOG(TEXT("UIConduct: menu - %s / %s / options %d"), *Pp->MenuTitle, *Pp->MenuText, Pp->MenuOptions.Num()); }
			if (Before < 48.f && ShotClock >= 48.f) FScreenshotRequest::RequestScreenshot(TEXT("Conduct-00-menu"), true, false);
			if (Before < 50.f && ShotClock >= 50.f && Pp) Pp->Choose(0);   // (asked firmly - won't listen)
			if (Before < 52.f && ShotClock >= 52.f) FScreenshotRequest::RequestScreenshot(TEXT("Conduct-01-refused"), true, false);
			if (Before < 54.f && ShotClock >= 54.f && Pp) Pp->Choose(0);   // (call airport security)
			if (ShotClock > 56.f && Pp && Pax.IsValid() && PC && Me)
			{
				// you keep watching the passenger
				PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), (Pax->GetActorLocation() + FVector(0, 0, 120.f) - PC->PlayerCameraManager->GetCameraLocation()).Rotation(), GetWorld()->GetDeltaSeconds(), 3.f));
				if ((ShotT += GetWorld()->GetDeltaSeconds()) > 6.f) { ShotT = 0.f; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Conduct-%02d"), 2 + ShotN++), true, false); }
			}
			if (ShotClock > 60.f && Pp && (!Pp->SceneOn() || ShotClock > 280.f) && Before <= ShotClock) { static bool bEnd = false; if (!bEnd) { bEnd = true; ADP_LOG(TEXT("UIConduct: the scene ended at %.0f s"), ShotClock); } if (ShotClock > 64.f) ADP_SHOT_EXIT(); }
		}
}

// -UIShot: the strollers, the coaches, the service doors and the jetways
void AADPHUD::TickShotsJetways(float Dt, const float Before, float& ShotClock)
{
		if (FParse::Param(FCommandLine::Get(), TEXT("UIStrollers"))) TestStrollers(Before, ShotClock);
		if (FParse::Param(FCommandLine::Get(), TEXT("UICoaches"))) TestCoaches(Before, ShotClock);
		if (FParse::Param(FCommandLine::Get(), TEXT("UICoachUse"))) TestCoachUse(Before, ShotClock);
		// -UISvcDoor (owner, 2026-11-19: "you can't get in or out through the jetway's service door"): jetway 1's service
		// door opened; what stands in the doorway (a capsule swept from inside to outside, every hit and its part); then
		// you walk out through it and back in, your place logged
		if (FParse::Param(FCommandLine::Get(), TEXT("UISvcDoor")))
		{
			APlayerController* PC = GetOwningPlayerController();
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			static FVector SMid, SOut; static bool bHave = false; static float LogT = 0.f;
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			if (Before < 42.f && ShotClock >= 42.f && JR && Me && (bHave = JR->ServiceDoorFrame(0, SMid, SOut)))
			{
				JR->SetServiceDoor(0, true);
				const float Hh = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				Me->TeleportTo(SMid - SOut * 120.f + FVector(0, 0, Hh + 5.f), SOut.Rotation());
				ADP_LOG(TEXT("UISvcDoor: door at %s, out %s; you inside at %s"), *SMid.ToString(), *SOut.ToString(), *Me->GetActorLocation().ToString());
			}
			if (Before < 46.f && ShotClock >= 46.f && bHave && Me)
			{
				const float Rr = Me->GetCapsuleComponent()->GetScaledCapsuleRadius(), Hh = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				FCollisionQueryParams Q(SCENE_QUERY_STAT(SvcDoor), true, Me);
				TArray<FHitResult> Hits;
				// (from the floor inside: the door's middle is about 1 m up)
				FHitResult Fl; float FloorIn = SMid.Z - 103.f;
				if (GetWorld()->LineTraceSingleByChannel(Fl, SMid - SOut * 120.f + FVector(0, 0, 50.f), SMid - SOut * 120.f - FVector(0, 0, 300.f), ECC_Visibility, Q)) FloorIn = Fl.ImpactPoint.Z;
				const FVector A = FVector(SMid.X, SMid.Y, FloorIn + Hh + 2.f) - SOut * 120.f, B = FVector(SMid.X, SMid.Y, FloorIn + Hh + 2.f) + SOut * 160.f;
				// what is in the doorway itself now (the leaf open): a thin box across the opening, body height
				{
					TArray<FOverlapResult> Ov; const FVector Across = FVector::CrossProduct(SOut, FVector::UpVector);
					GetWorld()->OverlapMultiByChannel(Ov, FVector(SMid.X, SMid.Y, FloorIn + 100.f), FRotationMatrix::MakeFromXY(SOut, Across).ToQuat(), ECC_Pawn, FCollisionShape::MakeBox(FVector(4.f, 40.f, 70.f)), Q);
					for (const FOverlapResult& O : Ov) { FString Part = TEXT("?"); if (ABabylonModel* Bm = Cast<ABabylonModel>(O.GetActor())) Part = Bm->NodeAt(O.GetComponent(), O.ItemIndex); ADP_LOG(TEXT("UISvcDoor:   in the doorway: %s item %d part %s"), O.GetComponent() ? *O.GetComponent()->GetName() : TEXT("-"), O.ItemIndex, *Part); }
					ADP_LOG(TEXT("UISvcDoor:   %d things in the doorway at body height"), Ov.Num());
				}
				GetWorld()->SweepMultiByChannel(Hits, A, B, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Rr, Hh), Q);
				ADP_LOG(TEXT("UISvcDoor: capsule r %.0f hh %.0f swept out: %d hits"), Rr, Hh, Hits.Num());
				for (const FHitResult& H : Hits)
				{
					FString Part = TEXT("?"); if (ABabylonModel* Bm = Cast<ABabylonModel>(H.GetActor())) Part = Bm->NodeAt(H.GetComponent(), H.Item);
					ADP_LOG(TEXT("UISvcDoor:   hit %s / %s item %d part %s at %.0f cm along, impact height %+.0f, blocking %d"), H.GetActor() ? *H.GetActor()->GetName() : TEXT("-"), H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("-"), H.Item, *Part,
						FVector::DotProduct(H.Location - SMid, SOut), H.ImpactPoint.Z - SMid.Z, H.bBlockingHit ? 1 : 0);
				}
				// the floor either side
				for (const float Dd : {-60.f, 0.f, 60.f, 120.f})
				{
					FHitResult F; const FVector P = SMid + SOut * Dd;
					const bool bF = GetWorld()->LineTraceSingleByChannel(F, P + FVector(0, 0, 150.f), P - FVector(0, 0, 400.f), ECC_Visibility, Q);
					ADP_LOG(TEXT("UISvcDoor:   floor at %+.0f cm: %s (height %+.0f) %s"), Dd, bF ? TEXT("yes") : TEXT("none"), bF ? F.ImpactPoint.Z - SMid.Z : 0.f, bF && F.GetComponent() ? *F.GetComponent()->GetName() : TEXT(""));
				}
			}
			if (ShotClock >= 47.f && ShotClock < 53.f && bHave && Me) Me->AddMovementInput(SOut, 1.f);
			if (ShotClock >= 54.f && ShotClock < 60.f && bHave && Me) Me->AddMovementInput(-SOut, 1.f);
			if (ShotClock >= 46.f && ShotClock < 61.f && bHave && Me && (LogT += GetWorld()->GetDeltaSeconds()) > 0.5f)
			{
				LogT = 0.f;
				// (on the way back in: what is in front of you)
				if (ShotClock > 54.f)
				{
					FHitResult Hb; FCollisionQueryParams Qb(SCENE_QUERY_STAT(SvcBack), true, Me);
					const UCapsuleComponent* Cc = Me->GetCapsuleComponent();
					if (GetWorld()->SweepSingleByChannel(Hb, Me->GetActorLocation(), Me->GetActorLocation() - SOut * 40.f, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Cc->GetScaledCapsuleRadius(), Cc->GetScaledCapsuleHalfHeight()), Qb))
					{
						FString Part = TEXT("?"); if (ABabylonModel* Bm = Cast<ABabylonModel>(Hb.GetActor())) Part = Bm->NodeAt(Hb.GetComponent(), Hb.Item);
						ADP_LOG(TEXT("UISvcDoor:   ahead: %s part %s, impact %+.0f cm over your feet, normal %s"), Hb.GetComponent() ? *Hb.GetComponent()->GetName() : TEXT("-"), *Part, Hb.ImpactPoint.Z - (Me->GetActorLocation().Z - Cc->GetScaledCapsuleHalfHeight()), *Hb.ImpactNormal.ToString());
					}
				}
				ADP_LOG(TEXT("UISvcDoor t %.1f: you %+.0f cm out of the doorway, %+.0f along it, height %+.0f"), ShotClock, FVector::DotProduct(Me->GetActorLocation() - SMid, SOut),
					FVector::DotProduct(Me->GetActorLocation() - SMid, FVector::CrossProduct(SOut, FVector::UpVector)), Me->GetActorLocation().Z - SMid.Z);
			}
			if (Before < 61.f && ShotClock >= 61.f) ADP_SHOT_EXIT();
		}
		// -UIJetwayRide (owner, 2026-11-16: you and every MetaHuman one with the moving jetway): you stand in jetway 1's cab
		// and it pulls back at 10x; your distance from the cab's middle logged every half second (carried: it stays put)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIJetwayRide")))
		{
			APlayerController* PC = GetOwningPlayerController();
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			static float LogT = 0.f;
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			if (Before < 44.f && ShotClock >= 44.f && JR && Me)
			{
				FVector Mid, Fr; if (JR->CabView(0, Mid, Fr)) { Me->TeleportTo(Mid - Fr * 60.f + FVector(0, 0, 60.f), Fr.Rotation()); ADP_LOG(TEXT("UIJetwayRide: you in the cab at %s"), *Me->GetActorLocation().ToString()); }
			}
			if (Before < 48.f && ShotClock >= 48.f && JR) { AJetwayRigs::Speed = 10.f; ADP_LOG(TEXT("UIJetwayRide: undock %d"), JR->Undock(0) ? 1 : 0); }
			if (ShotClock >= 46.f && ShotClock < 75.f && JR && Me && (LogT += GetWorld()->GetDeltaSeconds()) > 0.5f)
			{
				LogT = 0.f; FVector Mid, Fr; JR->CabView(0, Mid, Fr);
				ADP_LOG(TEXT("UIJetwayRide t %.1f: state %d, you %.0f cm from the cab's middle (height %+.0f), on %s"), ShotClock, (int32)JR->State(0), FVector::Dist2D(Me->GetActorLocation(), Mid), Me->GetActorLocation().Z - Mid.Z,
					Me->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent() ? *Me->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent()->GetName() : TEXT("nothing"));
			}
			if (Before < 76.f && ShotClock >= 76.f) ADP_SHOT_EXIT();
		}
		// -UIJwWalls (owner, 2026-11-19: the walls round the console and in the rotunda should wear the tunnel's metal plate):
		// four quick pictures - the console and the wall behind it, the cab's other walls, the rotunda each way - then out
		if (FParse::Param(FCommandLine::Get(), TEXT("UIJwWalls")))
		{
			APlayerController* PC = GetOwningPlayerController();
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			static TWeakObjectPtr<ACameraActor> WCam;
			auto Look = [&](int32 V)
			{
				FVector Ro, Dr, Mid, Fr; if (!PC || !JR || !JR->Frame(0, Ro, Dr) || !JR->CabView(0, Mid, Fr)) return;
				const FVector Con = JR->Console(0); const FVector Dir = (Dr - Ro).GetSafeNormal2D();
				FHitResult H; FCollisionQueryParams Qf(SCENE_QUERY_STAT(JwWalls), true);
				FVector Eye, At;
				const FVector ToMid = (Mid - Con).GetSafeNormal2D(); const float Ez = Con.Z + 60.f;   // (eye height in the cab: the console stands about 1 m up)
				switch (V)
				{
				case 0: Eye = Con + ToMid * 190.f; Eye.Z = Ez; At = Con - ToMid * 60.f; At.Z = Con.Z + 30.f; break;   // the console and the wall behind it
				case 1: Eye = Mid + Fr * 90.f; Eye.Z = Ez; At = Mid - Fr * 300.f; At.Z = Ez - 20.f; break;            // the cab, looking back to the tunnel
				case 2: Eye = Ro + Dir * 60.f; At = Ro - Dir * 200.f; break;                                          // the rotunda, towards the building
				case 3: Eye = Ro - Dir * 80.f; At = Ro + Dir * 300.f; break;                                          // the rotunda, towards the tunnel
				default: Eye = Ro + (Dr - Ro) * 0.45f; At = Ro + (Dr - Ro) * 0.45f + FVector(-Dir.Y, Dir.X, 0.f) * 150.f + Dir * 120.f; break;   // the tunnel's own wall, for comparison
				}
				if (V >= 2 && GetWorld()->LineTraceSingleByChannel(H, Eye + FVector(0, 0, 120.f), Eye - FVector(0, 0, 400.f), ECC_Visibility, Qf)) { Eye.Z = H.ImpactPoint.Z + 165.f; At.Z = Eye.Z - 25.f; }
				// (owner, 2026-11-19: the console picture from standing eye height - the floor found under the eye, 1.65 m up,
				// looking the same way as before)
				if (V == 0 && GetWorld()->LineTraceSingleByChannel(H, FVector(Eye.X, Eye.Y, Con.Z + 20.f), FVector(Eye.X, Eye.Y, Con.Z - 300.f), ECC_Visibility, Qf)) { const float Fz = H.ImpactPoint.Z; Eye.Z = Fz + 165.f; At.Z = Fz + 95.f; }
				if (!WCam.IsValid()) WCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
				if (WCam.IsValid()) { WCam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation()); WCam->GetCameraComponent()->SetConstraintAspectRatio(false); WCam->GetCameraComponent()->SetFieldOfView(85.f); PC->SetViewTarget(WCam.Get()); }
				// (owner, 2026-11-19, his marked picture of view 1: what is at the spots he ringed - the part and its material)
				if (V == 0)
				{
					const FRotator Rv = (At - Eye).Rotation(); const FRotationMatrix Rm(Rv);
					const FVector Fw = Rm.GetUnitAxis(EAxis::X), Rt = Rm.GetUnitAxis(EAxis::Y), Upv = Rm.GetUnitAxis(EAxis::Z);
					const float Tx = FMath::Tan(FMath::DegreesToRadians(85.f * 0.5f)), Ty = Tx * 1080.f / 1920.f;
					const FVector2D Spots[] = { FVector2D(1270, 50), FVector2D(1150, 300), FVector2D(1150, 930), FVector2D(530, 320), FVector2D(620, 250), FVector2D(450, 450), FVector2D(150, 450), FVector2D(1240, 690), FVector2D(1650, 500), FVector2D(1450, 750), FVector2D(1800, 250), FVector2D(820, 355), FVector2D(860, 150), FVector2D(800, 600), FVector2D(1300, 620) };
					for (const FVector2D& Sp : Spots)
					{
						const float Nx = (Sp.X / 1920.f) * 2.f - 1.f, Ny = 1.f - (Sp.Y / 1080.f) * 2.f;
						const FVector Ray = (Fw + Rt * Nx * Tx + Upv * Ny * Ty).GetSafeNormal();
						FHitResult Hs; FCollisionQueryParams Qs(SCENE_QUERY_STAT(JwSpot), true);
						if (GetWorld()->LineTraceSingleByChannel(Hs, Eye, Eye + Ray * 800.f, ECC_Visibility, Qs))
						{
							FString Part = TEXT("?"); if (ABabylonModel* Bm = Cast<ABabylonModel>(Hs.GetActor())) Part = Bm->NodeAt(Hs.GetComponent(), Hs.Item);
							UMaterialInterface* Mi = Hs.GetComponent() ? Hs.GetComponent()->GetMaterial(0) : nullptr;
							UStaticMeshComponent* Smc = Cast<UStaticMeshComponent>(Hs.GetComponent());
							ADP_LOG(TEXT("UIJwWalls: spot (%.0f, %.0f): %s, part %s, material %s, mesh %s, %.0f cm away, normal %s"), Sp.X, Sp.Y, Hs.GetComponent() ? *Hs.GetComponent()->GetName() : TEXT("-"), *Part, Mi ? *Mi->GetName() : TEXT("-"),
								Smc && Smc->GetStaticMesh() ? *Smc->GetStaticMesh()->GetName() : TEXT("-"), Hs.Distance, *Hs.ImpactNormal.ToString());
						}
						else ADP_LOG(TEXT("UIJwWalls: spot (%.0f, %.0f): nothing"), Sp.X, Sp.Y);
					}
				}
			};
			static const TCHAR* WNames[] = { TEXT("JwWalls-1-console"), TEXT("JwWalls-2-cab-back"), TEXT("JwWalls-3-rotunda-in"), TEXT("JwWalls-4-rotunda-out"), TEXT("JwWalls-5-tunnel-wall") };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); if (JR) JR->Dock(0); }
			for (int32 k = 0; k < 5; ++k)
			{
				const float T0 = 50.f + k * 5.f;
				if (Before < T0 && ShotClock >= T0) Look(k);
				if (Before < T0 + 3.5f && ShotClock >= T0 + 3.5f && PC) { PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1920x1080 filename=%s"), WNames[k]), true); ADP_LOG(TEXT("UIJwWalls: picture %s"), WNames[k]); }
			}
			if (Before < 77.f && ShotClock >= 77.f) ADP_SHOT_EXIT();
		}
		// -UIJetwayViews (owner, 2026-11-16: "8 different jetway views, also from inside, also looking at the cab itself,
		// also the cab seen directly towards the door" - high detail PNG): jetway 1, 4K pictures (HighResShot)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIJetwayViews")))
		{
			APlayerController* PC = GetOwningPlayerController();
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			static TWeakObjectPtr<ACameraActor> VCam;
			auto Aim = [&](int32 V)
			{
				FVector Ro, Dr, Mid, Fr; if (!PC || !JR || !JR->Frame(0, Ro, Dr) || !JR->CabView(0, Mid, Fr)) return;
				const FVector Con = JR->Console(0), Dir = (Dr - Ro).GetSafeNormal2D(), Perp(-Dir.Y, Dir.X, 0.f), M = (Ro + Dr) / 2;
				const FVector Pf(-Fr.Y, Fr.X, 0.f);
				const float EyeZ = Con.Z + 55.f;   // (eye height inside: the console stands about 1 m off the floor)
				FVector Eye, At; float Fov = 70.f;
				switch (V)
				{
				case 0: Eye = M + Perp * 3600.f + Dir * 1200.f + FVector(0, 0, 1400.f); At = M + Dir * 600.f; Fov = 60.f; break;          // the whole jetway at the aircraft
				case 1: Eye = M + Perp * 2300.f + FVector(0, 0, -200.f); At = M + FVector(0, 0, -100.f); Fov = 65.f; break;               // from the side, from the apron
				case 2: { const FVector Side = FVector::DotProduct(Pf, Mid - Ro) > 0 ? Pf : -Pf; Eye = Mid + Side * 1100.f - Fr * 250.f + FVector(0, 0, -150.f); At = Mid; Fov = 55.f; break; }   // the cab itself, from the apron side away from the building
				case 3: Eye = Mid + Fr * 1000.f + FVector(0, 0, 20.f); At = Mid + FVector(0, 0, 20.f); Fov = 60.f; break;                 // the cab straight towards its doorway
				case 4: Eye = Ro + (Dr - Ro) * 0.22f; Eye.Z = FMath::Lerp(Ro.Z, EyeZ, 0.22f) + 40.f; At = Ro + (Dr - Ro) * 0.95f; At.Z = EyeZ; Fov = 75.f; break;   // inside the tunnel, down it to the cab
				case 5: Eye = Mid - Fr * 120.f; Eye.Z = EyeZ; At = Mid + Fr * 400.f; At.Z = EyeZ - 20.f; Fov = 80.f; break;                // inside the cab, at the doorway
				case 6: Eye = Con + (Mid - Con).GetSafeNormal2D() * 110.f; At = Con; Fov = 60.f; break;    // the control panel, standing right in front of it (owner: turned towards it)
				default: Eye = M + Perp * 3000.f + Dir * 2200.f + FVector(0, 0, 900.f); At = M + Dir * 900.f; Fov = 60.f; break;          // at night, moving, the beacons on
				}
				// the inside views at standing eye height: the floor straight below found, the eye 1.65 m above it (owner, 2026-11-16:
				// the camera sat almost on the floor), looking level
				if (V >= 4 && V <= 6)
				{
					FHitResult H; FCollisionQueryParams Qf(SCENE_QUERY_STAT(JetwayEye), true);
					if (APawn* Me = PC->GetPawn()) Qf.AddIgnoredActor(Me);
					if (GetWorld()->LineTraceSingleByChannel(H, Eye + FVector(0, 0, 120.f), Eye - FVector(0, 0, 400.f), ECC_Visibility, Qf)) { const float Lift = H.ImpactPoint.Z + 165.f - Eye.Z; Eye.Z += Lift; At.Z += Lift; }
					if (V == 6) At.Z = Eye.Z - 70.f;   // (looking at the panel's top, a little down)
					if (V != 6) At.Z = Eye.Z - 15.f;
				}
				if (!VCam.IsValid()) VCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
				if (VCam.IsValid()) { VCam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation()); VCam->GetCameraComponent()->SetConstraintAspectRatio(false); VCam->GetCameraComponent()->SetFieldOfView(Fov); PC->SetViewTarget(VCam.Get()); }
				ADP_LOG(TEXT("UIJetwayViews: view %d eye %s"), V + 1, *Eye.ToString());
			};
			auto Shot = [&](const TCHAR* N) { if (PC) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 3840x2160 filename=%s"), N), true); ADP_LOG(TEXT("UIJetwayViews: 4K picture %s"), N); };
			static const TCHAR* Names[] = { TEXT("Jetway-1-docked-wide"), TEXT("Jetway-2-side"), TEXT("Jetway-3-cab"), TEXT("Jetway-4-cab-towards-door"), TEXT("Jetway-5-inside-tunnel"), TEXT("Jetway-6-inside-cab-door"), TEXT("Jetway-7-control-panel"), TEXT("Jetway-8-night-moving") };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); if (JR) JR->Dock(0); }   // (a June afternoon: November's noon sun hardly rises here)
			// docked views first (it starts docked at the A320), then at rest for the doorway, then at night moving
			const int32 Order[] = {0, 1, 2, 4, 5, 6};
			for (int32 k = 0; k < 6; ++k)
			{
				const float T0 = 50.f + k * 6.f;
				if (Before < T0 && ShotClock >= T0) Aim(Order[k]);
				if (Before < T0 + 4.f && ShotClock >= T0 + 4.f) Shot(Names[Order[k]]);
			}
			if (Before < 87.f && ShotClock >= 87.f && JR) { AJetwayRigs::Speed = 60.f; JR->Undock(0); }
			if (Before < 95.f && ShotClock >= 95.f) { AJetwayRigs::bBeaconTest = true; Aim(3); }   // (its lights as when it moves: the bar over the doorway lit)
			if (Before < 99.f && ShotClock >= 99.f) Shot(Names[3]);
			if (Before < 101.f && ShotClock >= 101.f && JR) { AJetwayRigs::bBeaconTest = false; ASunClock::HourOverride = 21.f; ASunClock::Refresh(); AJetwayRigs::Speed = 1.f; JR->Dock(0); Aim(7); }
			if (Before < 108.f && ShotClock >= 108.f) Shot(Names[7]);
			if (Before < 116.f && ShotClock >= 116.f) ADP_SHOT_EXIT();
		}
		// -UIJetwayVideo (owner, 2026-11-17: ONE video from one angle while it moves; and a fixed camera inside): jetway 1 pulls
		// back quickly, then docks at its real speed with the camera held still - outside (recorded by Tools/record_window.py)
		// or, with -Inside, a camera fixed in the first section looking down the tunnel, a 4K picture every 12 s (clip check)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIJetwayVideo")))
		{
			APlayerController* PC = GetOwningPlayerController();
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			static TWeakObjectPtr<ACameraActor> VdCam;
			const bool bIn = FParse::Param(FCommandLine::Get(), TEXT("Inside"));
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); if (JR) { AJetwayRigs::Speed = 12.f; JR->Undock(0); } }
			if (Before < 58.f && ShotClock >= 58.f && JR && PC)
			{
				FVector Ro, Dr; JR->Frame(0, Ro, Dr);
				const FVector Dir = (Dr - Ro).GetSafeNormal2D(), Perp(-Dir.Y, Dir.X, 0.f), M = (Ro + Dr) / 2;
				FVector Eye, At;
				if (bIn) { Eye = Ro + Dir * 450.f; Eye.Z = Ro.Z + 60.f; At = Dr; At.Z = Eye.Z - 120.f; }
				else { Eye = M + Perp * 3300.f + Dir * 1700.f + FVector(0, 0, 900.f); At = M + Dir * 1100.f + FVector(0, 0, -200.f); }
				VdCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
				if (VdCam.IsValid()) { VdCam->GetCameraComponent()->SetConstraintAspectRatio(false); VdCam->GetCameraComponent()->SetFieldOfView(bIn ? 80.f : 55.f); PC->SetViewTarget(VdCam.Get()); }
				if (!bIn) HideUI();   // (the video shows the jetway only: no bars, no map)
				ADP_LOG(TEXT("UIJetwayVideo: camera %s, %s"), bIn ? TEXT("inside") : TEXT("outside"), *Eye.ToString());
			}
			if (Before < 62.f && ShotClock >= 62.f && JR) { AJetwayRigs::Speed = 1.f; JR->Dock(0); ADP_LOG(TEXT("UIJetwayVideo: docking at real speed")); }
			if (bIn)
				for (int32 k = 0; k < 9; ++k)
				{
					const float T0 = 63.f + k * 12.f;
					if (Before < T0 && ShotClock >= T0 && PC) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 3840x2160 filename=Jetway-Inside-Fixed-%d"), k + 1), true);
				}
			if (JR && ShotClock > 62.f && JR->State(0) == AJetwayRigs::EState::Docked) { static float DoneAt = -1.f; if (DoneAt < 0.f) { DoneAt = ShotClock; ADP_LOG(TEXT("UIJetwayVideo: docked after %.0f s"), ShotClock - 62.f); } if (ShotClock > DoneAt + 6.f) ADP_SHOT_EXIT(); }
			if (Before < 240.f && ShotClock >= 240.f) ADP_SHOT_EXIT();
		}
		// -UINewGateJetways (2026-11-17, to-do 85): the new gates' jetways - gates 9 and 11 (west) and the wide-body gates
		// 13 (A380, three bridges) and 14-16 (B777, two each), 4K pictures from above and from the apron
		if (FParse::Param(FCommandLine::Get(), TEXT("UINewGateJetways")))
		{
			APlayerController* PC = GetOwningPlayerController();
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			static TWeakObjectPtr<ACameraActor> NCam;
			auto Group = [&](std::initializer_list<const TCHAR*> Ids, FVector& Ro, FVector& Dr) -> bool
			{
				int32 n = 0; Ro = Dr = FVector::ZeroVector;
				if (JR) for (int32 J = 0; !JR->Name(J).IsEmpty(); ++J)
					for (const TCHAR* Id : Ids) if (JR->Name(J) == Id) { FVector A, B; if (JR->Frame(J, A, B)) { Ro += A; Dr += B; ++n; } }
				if (!n) return false; Ro /= n; Dr /= n; return true;
			};
			auto Aim = [&](int32 V)
			{
				FVector Ro, Dr; bool bOk = false; float Back = 5200.f, Up = 3200.f, Side = 0.f, Fov = 55.f;
				switch (V)
				{
				case 0: bOk = Group({TEXT("J-9"), TEXT("J-11")}, Ro, Dr); Back = 9000.f; Up = 4200.f; break;
				case 1: bOk = Group({TEXT("J-9")}, Ro, Dr); Back = 2600.f; Up = 900.f; Side = 2600.f; break;
				case 2: bOk = Group({TEXT("J-13A"), TEXT("J-13B"), TEXT("J-13C")}, Ro, Dr); Back = 5200.f; Up = 3000.f; Side = -1500.f; break;
				case 3: bOk = Group({TEXT("J-13A"), TEXT("J-13B"), TEXT("J-13C")}, Ro, Dr); Back = 3000.f; Up = 300.f; Side = -2800.f; break;
				case 4: bOk = Group({TEXT("J-14A"), TEXT("J-14B")}, Ro, Dr); Back = 4500.f; Up = 2600.f; Side = -1500.f; break;
				default: bOk = Group({TEXT("J-13A"), TEXT("J-14A"), TEXT("J-15A"), TEXT("J-16A")}, Ro, Dr); Back = 15000.f; Up = 7000.f; Fov = 60.f; break;
				}
				if (!PC || !bOk) return;
				// (away from the building: jetway 1's rotunda-to-door line, squared to the nearer world axis)
				FVector Out(0.f, 1.f, 0.f); { FVector A, B; if (JR->Frame(0, A, B)) { const FVector D = B - A; Out = FMath::Abs(D.X) > FMath::Abs(D.Y) ? FVector(FMath::Sign(D.X), 0, 0) : FVector(0, FMath::Sign(D.Y), 0); } }
				const FVector Perp(-Out.Y, Out.X, 0.f), M = (Ro + Dr) / 2;
				const FVector Eye = M + Out * Back + Perp * Side + FVector(0, 0, Up);
				if (!NCam.IsValid()) NCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (M - Eye).Rotation());
				if (NCam.IsValid()) { NCam->SetActorLocationAndRotation(Eye, (M - Eye).Rotation()); NCam->GetCameraComponent()->SetConstraintAspectRatio(false); NCam->GetCameraComponent()->SetFieldOfView(Fov); PC->SetViewTarget(NCam.Get()); }
				ADP_LOG(TEXT("UINewGateJetways: view %d eye %s"), V + 1, *Eye.ToString());
			};
			static const TCHAR* Names[] = { TEXT("NewGates-1-west-9-11"), TEXT("NewGates-2-gate9-docked"), TEXT("NewGates-3-gate13-A380"), TEXT("NewGates-4-gate13-apron"), TEXT("NewGates-5-gate14-B777"), TEXT("NewGates-6-east-all") };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); }
			for (int32 k = 0; k < 6; ++k)
			{
				const float T0 = 46.f + k * 7.f;
				if (Before < T0 && ShotClock >= T0) Aim(k);
				if (Before < T0 + 5.f && ShotClock >= T0 + 5.f && PC) { PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 3840x2160 filename=%s"), Names[k]), true); }
			}
			if (Before < 92.f && ShotClock >= 92.f) ADP_SHOT_EXIT();
		}
		// -UIJetwayBeacons (owner, 2026-11-16: previews of the jetways' new warning beacons, by day and at night): jetway 1
		// pulled back to its rest place, its beacons flashing; pictures at 12:00 and 21:00 from beside the cab, from the
		// apron below it and from further off (the lights held on a flash for the pictures)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIJetwayBeacons")))
		{
			APlayerController* PC = GetOwningPlayerController();
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			static TWeakObjectPtr<ACameraActor> BCam;
			auto Aim = [&](int32 V)
			{
				FVector Ro, Dr; if (!PC || !JR || !JR->Frame(0, Ro, Dr)) return;
				const FVector Con = JR->Console(0), Dir = (Dr - Ro).GetSafeNormal2D(), Perp(-Dir.Y, Dir.X, 0.f);
				const FVector Eye = V == 3 ? Con + Dir * 450.f - Perp * 650.f + FVector(0, 0, 550.f) : V == 0 ? Con + Dir * 650.f + Perp * 650.f + FVector(0, 0, 200.f) : V == 1 ? Con + Dir * 350.f + Perp * 700.f + FVector(0, 0, -400.f) : Con + Dir * 1600.f + Perp * 2600.f + FVector(0, 0, 600.f);
				FVector At = V == 1 ? Con + FVector(0, 0, -150.f) : V == 3 ? Con + FVector(0, 0, 280.f) : Con + FVector(0, 0, 120.f);
				if (V == 1) { FHitResult H; FVector E2 = Eye; if (GetWorld()->LineTraceSingleByChannel(H, Eye + FVector(0, 0, 300.f), Eye - FVector(0, 0, 3000.f), ECC_Visibility)) { E2.Z = H.ImpactPoint.Z + 160.f; } At = Con - Dir * 100.f + FVector(0, 0, -200.f); const_cast<FVector&>(Eye) = E2; }
				if (!BCam.IsValid()) BCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
				if (BCam.IsValid()) { BCam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation()); BCam->GetCameraComponent()->SetConstraintAspectRatio(false); BCam->GetCameraComponent()->SetFieldOfView(V == 2 ? 55.f : 70.f); PC->SetViewTarget(BCam.Get()); }
			};
			auto Shot = [&](const TCHAR* N) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Beacon-%s"), N), false, false); };
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			if (Before < 42.f && ShotClock >= 42.f) { ASunClock::HourOverride = 12.f; ASunClock::Refresh(); }
			if (Before < 46.f && ShotClock >= 46.f && JR) { AJetwayRigs::Speed = 60.f; JR->Undock(0); AJetwayRigs::bBeaconTest = true; }
			if (Before < 56.f && ShotClock >= 56.f) { AJetwayRigs::BeaconForce = 1; Aim(0); }
			if (Before < 59.f && ShotClock >= 59.f) Shot(TEXT("day-1-cab"));
			if (Before < 60.f && ShotClock >= 60.f) Aim(1);
			if (Before < 63.f && ShotClock >= 63.f) Shot(TEXT("day-2-below"));
			if (Before < 63.5f && ShotClock >= 63.5f) Aim(3);
			if (Before < 66.f && ShotClock >= 66.f) Shot(TEXT("day-3-roof"));
			if (Before < 67.f && ShotClock >= 67.f) { ASunClock::HourOverride = 21.f; ASunClock::Refresh(); Aim(3); }
			if (Before < 68.5f && ShotClock >= 68.5f) Shot(TEXT("night-0-roof"));
			if (Before < 68.6f && ShotClock >= 68.6f) Aim(0);
			if (Before < 70.f && ShotClock >= 70.f) Shot(TEXT("night-1-cab"));
			if (Before < 70.5f && ShotClock >= 70.5f) Aim(1);
			if (Before < 73.f && ShotClock >= 73.f) Shot(TEXT("night-2-below"));
			if (Before < 74.f && ShotClock >= 74.f) Aim(2);
			if (Before < 77.f && ShotClock >= 77.f) Shot(TEXT("night-3-far"));
			if (Before < 78.f && ShotClock >= 78.f) AJetwayRigs::BeaconForce = 0;
			if (Before < 80.f && ShotClock >= 80.f) Shot(TEXT("night-4-far-dark-between-flashes"));
			if (Before < 83.f && ShotClock >= 83.f) ADP_SHOT_EXIT();
		}
		// -UIJetwayTest (owner, 2026-11-16: the jetways dock): jetway 1 at 10x speed pulls back from the aircraft to its rest
		// place and drives out again; pictures from the side and from above as it goes
		if (FParse::Param(FCommandLine::Get(), TEXT("UIJetwayTest")))
		{
			APlayerController* PC = GetOwningPlayerController();
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld());
			static TWeakObjectPtr<ACameraActor> JCam; static int32 View = 0;
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			auto Aim = [&](int32 V)
			{
				FVector Ro, Dr; if (!PC || !JR || !JR->Frame(0, Ro, Dr)) return;
				const FVector M = (Ro + Dr) / 2, Dir = (Dr - Ro).GetSafeNormal2D(), Perp(-Dir.Y, Dir.X, 0.f);
				const FVector Eye = V == 0 ? M + Perp * 3200.f + FVector(0, 0, 1400.f) : V == 1 ? M - Perp * 3200.f + FVector(0, 0, 1400.f) : M + FVector(0, 0, 4500.f) - Dir * 100.f;
				if (!JCam.IsValid()) JCam = GetWorld()->SpawnActor<ACameraActor>(Eye, (M - Eye).Rotation());
				if (JCam.IsValid()) { JCam->SetActorLocationAndRotation(Eye, (M - Eye).Rotation()); JCam->GetCameraComponent()->SetConstraintAspectRatio(false); JCam->GetCameraComponent()->SetFieldOfView(70.f); PC->SetViewTarget(JCam.Get()); }
			};
			auto Shot = [&](const TCHAR* N) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Jetway-%s"), N), false, false); };
			if (Before < 50.f && ShotClock >= 50.f) { ADP_LOG(TEXT("UIJetwayTest: %d jetways rigged"), JR ? JR->Num() : 0); Aim(0); }
			if (Before < 53.f && ShotClock >= 53.f) Shot(TEXT("1-docked-sideA"));
			if (Before < 54.f && ShotClock >= 54.f) Aim(1);
			if (Before < 56.f && ShotClock >= 56.f) Shot(TEXT("2-docked-sideB"));
			if (Before < 57.f && ShotClock >= 57.f) Aim(2);
			if (Before < 59.f && ShotClock >= 59.f) { Shot(TEXT("3-docked-above")); }
			if (Before < 60.f && ShotClock >= 60.f && JR) { AJetwayRigs::Speed = 10.f; JR->Undock(0); Aim(0); }
			if (Before < 64.f && ShotClock >= 64.f) Shot(TEXT("4-pulling-back"));
			if (Before < 72.f && ShotClock >= 72.f) Shot(TEXT("5-rest-sideA"));
			if (Before < 73.f && ShotClock >= 73.f) Aim(2);
			if (Before < 75.f && ShotClock >= 75.f) Shot(TEXT("6-rest-above"));
			if (Before < 76.f && ShotClock >= 76.f && JR) { JR->Dock(0); Aim(0); }
			if (Before < 82.f && ShotClock >= 82.f) Shot(TEXT("7-driving-out"));
			if (Before < 86.f && ShotClock >= 86.f) Shot(TEXT("8-crawl"));
			if (Before < 92.f && ShotClock >= 92.f) Shot(TEXT("9-docked-again"));
			if (Before < 95.f && ShotClock >= 95.f) ADP_SHOT_EXIT();
		}
}

// -UIShot: the escalators, the frame-rate walks, the drone, the running and the body
void AADPHUD::TickShotsRides(float Dt, const float Before, float& ShotClock)
{
		// -UIEscShots (owner, 2026-11-16: four escalators, the pair copied beside itself): pictures of them from the Grand
		// Hall, from the landing, from the side and at the guardrail's gap (plan metres: x = Unreal X, plan z = -Unreal Y)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIEscShots")))
		{
			APlayerController* PC = GetOwningPlayerController();
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			struct FV { const TCHAR* Name; FVector Eye, At; };
			static const FV EscViews[] = {
				{ TEXT("Esc4-FromHall"),    FVector(46.f, -15.f, 1.7f), FVector(24.f, -15.f, 3.5f) },
				{ TEXT("Esc4-FromLanding"), FVector(16.f, -15.f, 7.8f), FVector(34.f, -15.f, 1.0f) },
				{ TEXT("Esc4-Side"),        FVector(30.f, -2.5f, 4.0f), FVector(28.f, -15.f, 3.0f) },
				{ TEXT("Esc4-Gap"),         FVector(15.f, -6.f, 8.2f),  FVector(21.f, -15.f, 6.3f) } };
			for (int32 i = 0; i < 4; ++i)
			{
				const float T0 = 52.f + i * 5.f;
				if (PC && Before < T0 && ShotClock >= T0)
				{
					static TWeakObjectPtr<ACameraActor> ECam;
					const FVector Eye = EscViews[i].Eye * 100.f, At = EscViews[i].At * 100.f;
					if (!ECam.IsValid()) ECam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
					if (ECam.IsValid()) { ECam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation()); ECam->GetCameraComponent()->SetConstraintAspectRatio(false); ECam->GetCameraComponent()->SetFieldOfView(75.f); PC->SetViewTarget(ECam.Get()); }
				}
				if (Before < T0 + 3.f && ShotClock >= T0 + 3.f) FScreenshotRequest::RequestScreenshot(EscViews[i].Name, false, false);
			}
			if (Before < 75.f && ShotClock >= 75.f) ADP_SHOT_EXIT();
		}
		// -UIEscRide (owner, 2026-11-16: stuck stepping on at the bottom, stepping off at the top, and getting on the down
		// one from Floor 2): walks onto each end of both escalators and logs where you are every quarter second, and what
		// blocks you whenever you stop while walking
		if (FParse::Param(FCommandLine::Get(), TEXT("UIEscRide")))
		{
			static TWeakObjectPtr<AEscalatorPair> Esc; static int32 Leg = -1; static float LegT = 0.f, LogT = 0.f;
			APlayerController* PC = GetOwningPlayerController();
			ACharacter* Ch = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); for (TActorIterator<AEscalatorPair> It(GetWorld()); It; ++It) Esc = *It; Leg = 0; LegT = 0.f; ADP_LOG(TEXT("UIEscRide: escalators %s"), Esc.IsValid() ? TEXT("found") : TEXT("NOT found")); }
			if (Leg >= 0 && Ch && Esc.IsValid())
			{
				const FTransform ET = Esc->GetActorTransform();
				// (local: X across - 0 the up one, 162 the down one; -Y up the slope; the bottom comb at 0, the top at -1376)
				struct FLeg { const TCHAR* Name; float X, Y, Z, DirY; };
				static const FLeg Legs[] = { {TEXT("up, from the bottom"), 0.f, 350.f, 110.f, -1.f}, {TEXT("down, from Floor 2"), 162.f, -1376.f - 350.f, 710.f, 1.f}, {TEXT("up again, from the bottom near the side"), -25.f, 300.f, 110.f, -1.f} };
				if (Leg < UE_ARRAY_COUNT(Legs))
				{
					const FLeg& G = Legs[Leg];
					const FVector Dir = ET.TransformVectorNoScale(FVector(0, G.DirY, 0)).GetSafeNormal();
					if (LegT == 0.f) { Ch->TeleportTo(ET.TransformPosition(FVector(G.X, G.Y, G.Z)), Dir.Rotation()); PC->SetControlRotation(Dir.Rotation()); ADP_LOG(TEXT("UIEscRide: leg %d, %s"), Leg, G.Name); }
					LegT += Dt;
					if (LegT > 1.f) Ch->AddMovementInput(Dir, 1.f);
					LogT += Dt;
					if (LogT >= 0.25f && LegT > 1.f)
					{
						LogT = 0.f;
						const FVector L = ET.InverseTransformPosition(Ch->GetActorLocation() - FVector(0, 0, Ch->GetSimpleCollisionHalfHeight()));
						const float Sp = Ch->GetVelocity().Size2D();
						FString Block;
						if (Sp < 60.f)
						{
							FHitResult H; FCollisionQueryParams Q(TEXT("EscRide"), false, Ch);
							const FVector A = Ch->GetActorLocation();
							if (GetWorld()->SweepSingleByChannel(H, A, A + Dir * 40.f, FQuat::Identity, ECC_Pawn, Ch->GetCapsuleComponent()->GetCollisionShape(), Q))
							{
								const FVector HL = ET.InverseTransformPosition(H.ImpactPoint);
								Block = FString::Printf(TEXT("  BLOCKED by %s/%s at local (%.0f, u %.2f, h %.2f) normal %s"), *GetNameSafe(H.GetActor()), *GetNameSafe(H.GetComponent()), HL.X, -HL.Y / 100.f, HL.Z / 100.f, *ET.InverseTransformVectorNoScale(H.ImpactNormal).ToCompactString());
							}
							else Block = TEXT("  slow, nothing in front");
						}
						// what it stands on, and everything the capsule touches (a little fatter than itself)
						{
							const FFindFloorResult& F = Ch->GetCharacterMovement()->CurrentFloor;
							Block += FString::Printf(TEXT("  floor %s/%s z %.2f walkable %d"), *GetNameSafe(F.HitResult.GetActor()), *GetNameSafe(F.HitResult.GetComponent()), ET.InverseTransformPosition(F.HitResult.ImpactPoint).Z / 100.f, F.bWalkableFloor ? 1 : 0);
							TArray<FOverlapResult> O; FCollisionQueryParams Q2(TEXT("EscRide2"), true, Ch);
							const FCollisionShape Cap = FCollisionShape::MakeCapsule(Ch->GetCapsuleComponent()->GetScaledCapsuleRadius() + 3.f, Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.f);
							GetWorld()->OverlapMultiByChannel(O, Ch->GetActorLocation(), FQuat::Identity, ECC_Pawn, Cap, Q2);
							for (const FOverlapResult& R : O) if (R.GetComponent() && R.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block) Block += TEXT("  touches ") + GetNameSafe(R.GetActor()) + TEXT("/") + GetNameSafe(R.GetComponent());
						}
						ADP_LOG(TEXT("UIEscRide %d t %.2f: x %.0f u %.2f h %.2f speed %.0f mode %d%s"), Leg, LegT, L.X, -L.Y / 100.f, L.Z / 100.f, Sp, (int32)Ch->GetCharacterMovement()->MovementMode.GetValue(), *Block);
					}
					if (LegT > 14.f) { ++Leg; LegT = 0.f; }
				}
				else { Leg = -1; ADP_SHOT_EXIT(); }
			}
		}
		// -UISettingsShot: the Settings panel, a picture of each category (the neon redesign, 2026-11-16)
		if (FParse::Param(FCommandLine::Get(), TEXT("UISettingsShot")))
		{
			for (int32 k = 0; k < 7; ++k)
			{
				const float T0 = 40.f + k * 2.f;
				if (Before < T0 && ShotClock >= T0) { if (bGame) ToggleGame(); if (!bSettings) ToggleSettings(); SettingsCat = k; }
				if (Before < T0 + 1.f && ShotClock >= T0 + 1.f) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Settings_%d"), k), true, false);
			}
			if (Before < 55.f && ShotClock >= 55.f) ADP_SHOT_EXIT();
		}
		// -UIPerfStand: standing still in the Grand Hall for 75 s (five of the 15 s hitches) - to find a hitch's cause by
		// turning things off one at a time (-ExecCmds=...), the performance log counting the bad frames
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPerfStand")))
		{
			if (Before < 40.f && ShotClock >= 40.f)
			{
				if (bGame) ToggleGame();
				if (APawn* P = GetOwningPawn()) { P->TeleportTo(FTerminalPlan::ToWorld(75.f, 0.f, 15.f) + FVector(0, 0, 100.f), FRotator::ZeroRotator); }
				// (always at noon on midsummer's day: the same light every run, so runs compare - 2026-11-17)
				{ float H = 12.f; int32 Dy = 172; FParse::Value(FCommandLine::Get(), TEXT("StandHour="), H); FParse::Value(FCommandLine::Get(), TEXT("StandDay="), Dy); ASunClock::DayOverride = Dy; ASunClock::HourOverride = H; ASunClock::Refresh(); }   // (-StandHour=N: another hour)
				ADP_LOG(TEXT("UIPerfStand: standing in the Grand Hall"));
			}
			// (-UIBrowserOff: the menus' built-in browser taken away altogether - to see if a hitch is the browser's)
			if (Before < 50.f && ShotClock >= 50.f && FParse::Param(FCommandLine::Get(), TEXT("UIBrowserOff")) && GameBox.IsValid())
			{
				StaticCastSharedPtr<SBox>(GameBox)->SetContent(SNullWidget::NullWidget); Browser.Reset();
				ADP_LOG(TEXT("UIPerfStand: the menus' browser taken away"));
			}
			if (Before < 70.f && ShotClock >= 70.f) FScreenshotRequest::RequestScreenshot(FParse::Param(FCommandLine::Get(), TEXT("UIBrowserOff")) ? TEXT("Stand_BrowserOff") : TEXT("Stand_BrowserOn"), true, false);
			if (Before < 60.f && ShotClock >= 60.f) { ADPPerfLog::BeginSection(TEXT("standing still")); ADPPerfLog::SetAudit(ADPPerfLog::SceneAudit(GetWorld())); }
			// (-UIProfileGPU: one GPU timing of every pass, written to the log - where the graphics card's time goes)
			if (Before < 100.f && ShotClock >= 100.f && FParse::Param(FCommandLine::Get(), TEXT("UIProfileGPU")))
				if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(TEXT("ProfileGPU"));
			// (-UIDumpMem: what fills the graphics card's memory, to the log)
			if (Before < 98.f && ShotClock >= 98.f && FParse::Param(FCommandLine::Get(), TEXT("UIDumpMem")))
				if (APlayerController* PC = GetOwningPlayerController()) { PC->ConsoleCommand(TEXT("rhi.DumpMemory")); PC->ConsoleCommand(TEXT("r.Streaming.PoolSize")); PC->ConsoleCommand(TEXT("r.Shadow.Virtual.MaxPhysicalPages")); PC->ConsoleCommand(TEXT("r.Nanite.Streaming.StreamingPoolSize")); PC->ConsoleCommand(TEXT("ListTextures")); }
			// (-UIDumpFrame: one frame's CPU work, every timed task over 0.3 ms, game and render threads, to the log)
			if (Before < 95.f && ShotClock >= 95.f && FParse::Param(FCommandLine::Get(), TEXT("UIDumpFrame")))
				if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(TEXT("stat dumpave -num=60 -ms=0.4"));
			if (Before < 135.f && ShotClock >= 135.f) { ADP_LOG(TEXT("UIPerfStand: %s"), *ADPPerfLog::EndSection()); ADP_SHOT_EXIT(); }
		}
		// -UIPerfWalk: the stress walk (StressWalk.h), the game closing at its end (Tools/perf_walk.sh)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPerfWalk")) && Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ADPStressWalk::Begin(true); }
	// -UIPerfViews=<file>: fixed views measured, settings switched one at a time (PerfViews.cpp, to-do 269)
	{ FString Vf; if (Before < 40.f && ShotClock >= 40.f && FParse::Value(FCommandLine::Get(), TEXT("UIPerfViews="), Vf)) { if (bGame) ToggleGame(); ADPPerfViews::Begin(Vf); } }
	// -UICoachWalk: the coaches' own stress walk (to-do 146)
	if (FParse::Param(FCommandLine::Get(), TEXT("UICoachWalk")) && Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ADPStressWalk::BeginCoaches(true); }
	// -UIFullWalk: both in one go (the terminal, then the coaches)
	if (FParse::Param(FCommandLine::Get(), TEXT("UIFullWalk")) && Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ADPStressWalk::BeginAll(true); }
		// -UITitle: the title screen with its film, pictures with the interface at a few moments (-NoNativeTitle: the
		// page's own canvas instead of Unreal's, to compare)
		if (FParse::Param(FCommandLine::Get(), TEXT("UITitle")))
		{
			const TCHAR* Sfx = FParse::Param(FCommandLine::Get(), TEXT("NoNativeTitle")) ? TEXT("_page") : TEXT("");
			const float At[] = {44.f, 47.f, 51.f, 55.f, 59.f, 63.f};
			for (int32 i = 0; i < 6; ++i) if (Before < At[i] && ShotClock >= At[i]) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Title_%d%s"), i, Sfx), true, false);
			if (Before < 64.f && ShotClock >= 64.f) { ADP_LOG(TEXT("UITitle: Unreal drawing the film %d"), ADPTitleBg::IsOn() ? 1 : 0); ADP_SHOT_EXIT(); }
		}
		// -UIDrone: drone mode from the full-screen map: the button, flying low, boosting up to the clouds, the interface
		// hidden and back, and Esc back onto your feet where you stood
		if (FParse::Param(FCommandLine::Get(), TEXT("UIDrone")))
		{
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			static FVector StoodAt = FVector::ZeroVector;
			auto D = [this]() { return Drone.Get(); };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 14.f; ASunClock::Theme = 1; ASunClock::Refresh(); GoApron(); }
			if (Before < 41.f && ShotClock >= 41.f) { if (GetOwningPawn()) StoodAt = GetOwningPawn()->GetActorLocation(); ToggleMap(); }
			if (Before < 42.f && ShotClock >= 42.f) FScreenshotRequest::RequestScreenshot(TEXT("Drone_Map_Button"), true, false);
			if (Before < 43.f && ShotClock >= 43.f) { EnterDrone(); ADP_LOG(TEXT("UIDrone: in drone mode %d, map full %d"), Drone.IsValid() ? 1 : 0, HoloMap.IsValid() && HoloMap->IsFull() ? 1 : 0); }
			if (Before < 44.f && ShotClock >= 44.f && D()) D()->SetTestInput(1.f, 0.f, 0.3f, false);
			if (Before < 46.5f && ShotClock >= 46.5f) FScreenshotRequest::RequestScreenshot(TEXT("Drone_Low_UI"), true, false);
			if (Before < 47.f && ShotClock >= 47.f && D()) { ADP_LOG(TEXT("UIDrone: at the step %.1f m/s, height %.0f m"), D()->SpeedNow(), D()->HeightAbove()); D()->SetTestInput(0.3f, 0.f, 1.f, true); }
			if (Before < 55.f && ShotClock >= 55.f && D()) { ADP_LOG(TEXT("UIDrone: boosting %.0f m/s, height %.0f m"), D()->SpeedNow(), D()->HeightAbove()); D()->SetTestInput(0.f, 0.f, 0.f, false); if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(-25.f, PC->GetControlRotation().Yaw, 0.f)); }
			if (Before < 57.5f && ShotClock >= 57.5f) FScreenshotRequest::RequestScreenshot(TEXT("Drone_High_UI"), true, false);
			if (Before < 58.f && ShotClock >= 58.f) Shot(TEXT("Drone_High"));
			if (Before < 59.f && ShotClock >= 59.f) HideUI();
			if (Before < 60.f && ShotClock >= 60.f) Shot(TEXT("Drone_High_NoUI"));
			if (Before < 61.f && ShotClock >= 61.f) { OnEscape(); ADP_LOG(TEXT("UIDrone: Esc with the interface hidden: interface back %d, still flying %d"), bHidden ? 0 : 1, Drone.IsValid() ? 1 : 0); }
			if (Before < 62.f && ShotClock >= 62.f) { OnEscape(); APawn* Me = GetOwningPawn(); ADP_LOG(TEXT("UIDrone: Esc again: flying %d, on foot %d, %.1f m from where you stood"), Drone.IsValid() ? 1 : 0, Cast<AADPWalker>(Me) ? 1 : 0, Me ? FVector::Dist(Me->GetActorLocation(), StoodAt) / 100.f : -1.f); }
			if (Before < 63.5f && ShotClock >= 63.5f) Shot(TEXT("Drone_Back"));
			if (Before < 64.f && ShotClock >= 64.f) { ASunClock::DayOverride = -1; ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < 65.f && ShotClock >= 65.f) ADP_SHOT_EXIT();
		}
		// -UIRun: running and turning (owner, 2026-11-13): in first person the body must stay right under you (its pelvis
		// measured against your capsule every frame), and from behind the camera must glide, not jump (its offset from you
		// measured for jolts every frame); pictures looking down at your feet and of a turn from behind
		if (FParse::Param(FCommandLine::Get(), TEXT("UIRun")))
		{
			// (-NoShots: no pictures, so no stalled frames in the camera's measurement)
			auto Shot = [this](const TCHAR* Name) { if (FParse::Param(FCommandLine::Get(), TEXT("NoShots"))) return; if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			static float MaxDrift = 0.f, MaxJolt = 0.f; static FVector O1 = FVector::ZeroVector, O2 = FVector::ZeroVector; static int32 NO = 0;
			AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn());
			APlayerController* PCr = GetOwningPlayerController();
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 14.f; ASunClock::Theme = 1; ASunClock::Refresh(); GoTo(FVector(72.f, 0.f, -22.f), FVector(79.f, 1.7f, 10.f)); if (Wk) Wk->SetThirdPerson(false); }
			const bool bRunFP = ShotClock >= 41.f && ShotClock < 46.f, bRunTP = ShotClock >= 48.f && ShotClock < 54.f;
			if (Before < 47.f && ShotClock >= 47.f && Wk) Wk->SetThirdPerson(true);
			if (Wk && (bRunFP || bRunTP))
			{
				Wk->bRunHeld = true;
				Wk->AddMovementInput(Wk->GetActorForwardVector(), 1.f);
				// running a circle (FP), then straight and into a turn (TP)
				const float TurnSpeed = bRunFP ? 55.f : (ShotClock >= 50.f ? 70.f : 0.f);
				if (PCr) { FRotator R = PCr->GetControlRotation(); R.Yaw += TurnSpeed * GetWorld()->GetDeltaSeconds(); if (bRunFP) R.Pitch = ShotClock >= 43.f && ShotClock < 44.5f ? -55.f : -5.f; PCr->SetControlRotation(R); }
				if (bRunFP && ShotClock >= 42.f && Wk->HumanActor())
				{
					TArray<USkeletalMeshComponent*> Sk; Wk->HumanActor()->GetComponents<USkeletalMeshComponent>(Sk);
					for (USkeletalMeshComponent* S : Sk) if (S->GetName().StartsWith(TEXT("Body")))
					{
						const FVector Lp = Wk->GetActorTransform().InverseTransformPosition(S->GetBoneLocation(TEXT("pelvis")));
						const FVector Lf = Wk->GetActorTransform().InverseTransformPosition(S->GetBoneLocation(TEXT("foot_l")));
						MaxDrift = FMath::Max(MaxDrift, float(FVector(Lp.X, Lp.Y, 0.f).Size()));
						static float Next = 0.f; if (ShotClock >= Next) { Next = ShotClock + 0.25f; ADP_LOG(TEXT("UIRun: %.2f s pelvis (%.0f, %.0f, %.0f) left foot (%.0f, %.0f, %.0f) in your capsule's frame, %.0f cm/s"), ShotClock, Lp.X, Lp.Y, Lp.Z, Lf.X, Lf.Y, Lf.Z, Wk->GetVelocity().Size2D()); }
					}
				}
				if (bRunTP && ShotClock >= 49.f && PCr && PCr->PlayerCameraManager)
				{
					const FVector O = PCr->PlayerCameraManager->GetCameraLocation() - Wk->GetActorLocation();
					if (GetWorld()->GetDeltaSeconds() > 0.05f) NO = 0;   // (a picture being taken stalls the frame: not the camera)
					if (NO >= 2) { const float J = float((O - 2.f * O1 + O2).Size()); MaxJolt = FMath::Max(MaxJolt, J); if (J > 15.f) ADP_LOG(TEXT("UIRun: %.2f s camera jolt %.0f cm, offset now %s, dt %.3f"), ShotClock, J, *O.ToString(), GetWorld()->GetDeltaSeconds()); }
					O2 = O1; O1 = O; ++NO;
				}
			}
			if (Before < 44.f && ShotClock >= 44.f) Shot(TEXT("Run_FP_Feet"));
			// standing still in first person, looking straight down and a little ahead: your own body from your eyes
			if (ShotClock >= 40.5f && ShotClock < 41.f && PCr) PCr->AddPitchInput(30.f);   // trying to look straight down
			if (Before < 40.9f && ShotClock >= 40.9f) { Shot(TEXT("Run_FP_StandDown")); if (PCr && PCr->PlayerCameraManager) ADP_LOG(TEXT("UIRun: looking down as far as you can: %.1f degrees"), PCr->PlayerCameraManager->GetCameraRotation().Pitch); }
			if (Before < 45.5f && ShotClock >= 45.5f) Shot(TEXT("Run_FP_Ahead"));
			if (Before < 46.f && ShotClock >= 46.f) ADP_LOG(TEXT("UIRun: first person, the body's pelvis at most %.0f cm from your capsule while running"), MaxDrift);
			if (Before < 49.5f && ShotClock >= 49.5f) Shot(TEXT("Run_TP_Straight"));
			if (Before < 51.5f && ShotClock >= 51.5f) Shot(TEXT("Run_TP_Turn"));
			if (Before < 54.f && ShotClock >= 54.f) { ADP_LOG(TEXT("UIRun: third person, the camera's largest jolt %.1f cm over %d frames"), MaxJolt, NO); if (Wk) { Wk->bRunHeld = false; Wk->SetThirdPerson(false); } ASunClock::DayOverride = -1; ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < 55.f && ShotClock >= 55.f) ADP_SHOT_EXIT();
		}
		// -UIBody: you from behind in the hall: standing, then walking forward (your MetaHuman body in its outfit)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIBody")))
		{
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			// out of the canopy's shadow, in the sun before the entrance (the owner, 2026-11-12), from behind and from the front
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 14.f; ASunClock::Theme = 1; ASunClock::Refresh(); GoTo(FVector(72.f, 0.f, -22.f), FVector(79.f, 1.7f, 10.f)); if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(true); }
			if (Before < 46.f && ShotClock >= 46.f) Shot(TEXT("Body_Standing"));
			if (ShotClock >= 47.f && ShotClock < 51.f) if (APawn* Me = GetOwningPawn()) Me->AddMovementInput(Me->GetActorForwardVector(), 1.f);
			if (Before < 49.f && ShotClock >= 49.f) Shot(TEXT("Body_Walking"));
			// your body turned round to face the camera (the camera stays where it is behind the capsule)
			if (Before < 52.f && ShotClock >= 52.f) if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) if (AActor* H = Wk->HumanActor()) H->AddActorLocalRotation(FRotator(0.f, 180.f, 0.f));
			if (Before < 55.f && ShotClock >= 55.f) Shot(TEXT("Body_Front"));
			// close-ups (2026-11-15, the tattoo samples): a camera 55 cm from the right forearm, the left forearm, the neck
			FString TatSet; const bool bTat = FParse::Param(FCommandLine::Get(), TEXT("TattooSample")) || FParse::Value(FCommandLine::Get(), TEXT("Tattoos="), TatSet, false);
			auto Close = [this](const TCHAR* Bone, const FVector& Off, const TCHAR* Bone2 = nullptr)
			{
				AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn()); AActor* H = Wk ? Wk->HumanActor() : nullptr; if (!H) return;
				TArray<USkeletalMeshComponent*> Sk; H->GetComponents<USkeletalMeshComponent>(Sk);
				USkeletalMeshComponent* B = nullptr; for (USkeletalMeshComponent* S : Sk) if (S->GetName().StartsWith(TEXT("Body"))) B = S;
				if (!B) return;
				const FVector At = Bone2 ? (B->GetSocketLocation(Bone) + B->GetSocketLocation(Bone2)) * 0.5 : B->GetSocketLocation(Bone);   // (two joints: halfway between)
				const FVector Eye = At + H->GetActorTransform().TransformVectorNoScale(Off);
				if (APlayerController* PC = GetOwningPlayerController())
				{
					ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
					if (Cam) { Cam->GetCameraComponent()->SetConstraintAspectRatio(false); Cam->GetCameraComponent()->SetFieldOfView(40.f); PC->SetViewTarget(Cam); }
				}
			};
			if (bTat && Before < 56.f && ShotClock >= 56.f) Close(TEXT("lowerarm_r"), FVector(0.f, 55.f, 10.f));
			if (bTat && Before < 58.f && ShotClock >= 58.f) Shot(TEXT("Tattoo_RightArm"));
			if (bTat && Before < 59.f && ShotClock >= 59.f) Close(TEXT("lowerarm_l"), FVector(0.f, 55.f, 10.f), TEXT("hand_l"));
			if (bTat && Before < 61.f && ShotClock >= 61.f) Shot(TEXT("Tattoo_LeftForearm"));
			if (bTat && Before < 62.f && ShotClock >= 62.f) Close(TEXT("neck_02"), FVector(30.f, 35.f, 5.f));
			if (bTat && Before < 64.f && ShotClock >= 64.f) Shot(TEXT("Tattoo_Neck"));
			// (2026-11-15, the tattoo places) each place seen from its own side, the direction taken from the skeleton: the
			// left from the collarbones, the front from the jaw (the face's bones)
			auto Side = [this](const TCHAR* Bone, const TCHAR* Bone2, int32 Dir, float Dist, float Up)
			{
				AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn()); AActor* H = Wk ? Wk->HumanActor() : nullptr; if (!H) return;
				TArray<USkeletalMeshComponent*> Sk; H->GetComponents<USkeletalMeshComponent>(Sk);
				USkeletalMeshComponent* B = nullptr; USkeletalMeshComponent* F = nullptr;
				for (USkeletalMeshComponent* S : Sk) { if (S->GetName().StartsWith(TEXT("Body"))) B = S; else if (S->GetName().StartsWith(TEXT("Face"))) F = S; }
				if (!B) return;
				const FVector At = Bone2 ? (B->GetSocketLocation(Bone) + B->GetSocketLocation(Bone2)) * 0.5 : B->GetSocketLocation(Bone);
				FVector Left = (B->GetSocketLocation(TEXT("clavicle_l")) - B->GetSocketLocation(TEXT("clavicle_r"))).GetSafeNormal2D();
				FVector Fwd = F ? (F->GetSocketLocation(TEXT("FACIAL_C_Jaw")) - B->GetSocketLocation(TEXT("neck_02"))).GetSafeNormal2D() : FVector::CrossProduct(FVector::UpVector, Left);
				const FVector D = Dir == 0 ? Left : Dir == 1 ? -Left : Dir == 2 ? -Fwd : Fwd;      // (0 left, 1 right, 2 back, 3 front)
				const FVector Eye = At + D * Dist + FVector(0, 0, Up);
				if (APlayerController* PC = GetOwningPlayerController())
					if (ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation()))
					{ Cam->GetCameraComponent()->SetConstraintAspectRatio(false); Cam->GetCameraComponent()->SetFieldOfView(40.f); PC->SetViewTarget(Cam); }
			};
			if (bTat && Before < 65.f && ShotClock >= 65.f) Side(TEXT("upperarm_r"), TEXT("hand_r"), 1, 95.f, 10.f);
			if (bTat && Before < 67.f && ShotClock >= 67.f) Shot(TEXT("Tattoo_Place_RightArm"));
			if (bTat && Before < 68.f && ShotClock >= 68.f) Side(TEXT("upperarm_l"), TEXT("hand_l"), 0, 95.f, 10.f);
			if (bTat && Before < 70.f && ShotClock >= 70.f) Shot(TEXT("Tattoo_Place_LeftArm"));
			if (bTat && Before < 71.f && ShotClock >= 71.f) Side(TEXT("hand_l"), TEXT("middle_02_l"), 0, 32.f, 6.f);
			if (bTat && Before < 73.f && ShotClock >= 73.f) Shot(TEXT("Tattoo_Place_LeftHand"));
			if (bTat && Before < 74.f && ShotClock >= 74.f) Side(TEXT("neck_02"), nullptr, 0, 40.f, 2.f);
			if (bTat && Before < 76.f && ShotClock >= 76.f) Shot(TEXT("Tattoo_Place_NeckLeft"));
			if (bTat && Before < 77.f && ShotClock >= 77.f) Side(TEXT("neck_02"), nullptr, 2, 40.f, 4.f);
			if (bTat && Before < 79.f && ShotClock >= 79.f) Shot(TEXT("Tattoo_Place_NeckBack"));
			if (bTat && Before < 80.f && ShotClock >= 80.f) Side(TEXT("neck_02"), nullptr, 3, 42.f, -2.f);
			if (bTat && Before < 82.f && ShotClock >= 82.f) Shot(TEXT("Tattoo_Place_Throat"));
			if (bTat && Before < 83.f && ShotClock >= 83.f) Side(TEXT("hand_r"), TEXT("middle_02_r"), 1, 32.f, 6.f);
			if (bTat && Before < 85.f && ShotClock >= 85.f) Shot(TEXT("Tattoo_Place_RightHand"));
			if (bTat && Before < 86.f && ShotClock >= 86.f) Side(TEXT("calf_l"), TEXT("foot_l"), 0, 75.f, 5.f);
			if (bTat && Before < 88.f && ShotClock >= 88.f) Shot(TEXT("Tattoo_Place_LeftCalf"));
			if (bTat && Before < 89.f && ShotClock >= 89.f) Side(TEXT("thigh_l"), TEXT("calf_l"), 0, 85.f, 5.f);
			if (bTat && Before < 91.f && ShotClock >= 91.f) Shot(TEXT("Tattoo_Place_LeftThigh"));
			const float End = bTat ? 93.f : 57.f;
			if (Before < End - 1.f && ShotClock >= End - 1.f) { if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(false); ASunClock::DayOverride = -1; ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < End && ShotClock >= End) ADP_SHOT_EXIT();
		}
		// -UIHallWalk: you walking in the main hall of the passenger terminal (owner, 2026-11-12), from behind and from the front
		if (FParse::Param(FCommandLine::Get(), TEXT("UIHallWalk")))
		{
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 14.f; ASunClock::Theme = 1; ASunClock::Refresh(); GoTo(FVector(58.f, 0.f, 4.f), FVector(88.f, 1.7f, 22.f)); if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(true); }
			if (ShotClock >= 44.f && ShotClock < 49.f) if (APawn* Me = GetOwningPawn()) Me->AddMovementInput(Me->GetActorForwardVector(), 1.f);
			if (Before < 47.f && ShotClock >= 47.f) Shot(TEXT("Hall_Walking_Behind"));
			if (Before < 50.f && ShotClock >= 50.f) if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) if (AActor* H = Wk->HumanActor()) H->AddActorLocalRotation(FRotator(0.f, 180.f, 0.f));
			if (ShotClock >= 51.f && ShotClock < 55.f) if (APawn* Me = GetOwningPawn()) Me->AddMovementInput(-Me->GetActorForwardVector(), 1.f);
			if (Before < 53.5f && ShotClock >= 53.5f) Shot(TEXT("Hall_Walking_Front"));
			if (Before < 56.f && ShotClock >= 56.f) { if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(false); ASunClock::DayOverride = -1; ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < 57.f && ShotClock >= 57.f) ADP_SHOT_EXIT();
		}
		// -UINewGame: the real thing, driven as the page's overlay would (hover, choose, the panel, done): the title screen's
		// New game, she hovered, chosen, the creator panel, and on into the game's own new-game flow
		if (FParse::Param(FCommandLine::Get(), TEXT("UINewGame")))
		{
			auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(Name, true, false); };
			auto Js = [this](const TCHAR* Code) { if (Browser.IsValid()) Browser->ExecuteJavascript(Code); };
			if (Before < 40.f && ShotClock >= 40.f) { if (!bGame) ToggleGame(); }
			if (Before < 46.f && ShotClock >= 46.f) Js(TEXT("(function(){ var u = window.ue && ue.adp; if (u && u.newgame) u.newgame(); })()"));
			if (Before < 51.f && ShotClock >= 51.f) Shot(TEXT("NewGame_Choose"));
			// the real screen as frames for an animation (owner): the choice moving, the pick, the walk-out, the tubes, the panel
			static int32 AnimFrame = 0;
			if (ShotClock >= 51.f && ShotClock < 68.f && int32(ShotClock / 0.3f) != int32(Before / 0.3f)) Shot(*FString::Printf(TEXT("NewGame_Anim_%03d"), AnimFrame++));
			if (Before < 51.5f && ShotClock >= 51.5f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'ArrowRight'}))"));   // him first
			if (Before < 52.f && ShotClock >= 52.f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'ArrowLeft'}))"));
			if (Before < 55.f && ShotClock >= 55.f) Shot(TEXT("NewGame_SheLit"));
			if (Before < 56.f && ShotClock >= 56.f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter'}))"));
			if (Before < 66.f && ShotClock >= 66.f) Shot(TEXT("NewGame_Creator"));
			if (Before < 67.f && ShotClock >= 67.f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'Backspace'}))"));   // Back: the reverse
			if (Before < 71.f && ShotClock >= 71.f) Shot(TEXT("NewGame_BackHalfway"));
			if (Before < 76.f && ShotClock >= 76.f) Shot(TEXT("NewGame_BackAtChoice"));
			if (Before < 77.f && ShotClock >= 77.f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter'}))"));
			if (Before < 87.f && ShotClock >= 87.f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter'}))"));   // Next: your pet
			if (Before < 87.5f && ShotClock >= 87.5f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'ArrowUp'})); window.dispatchEvent(new KeyboardEvent('keydown', {key: 'ArrowUp'}))"));   // Dog
			if (Before < 88.f && ShotClock >= 88.f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'ArrowRight'}))"));   // the second coat
			if (Before < 89.f && ShotClock >= 89.f) Shot(TEXT("NewGame_Pet"));
			if (Before < 90.f && ShotClock >= 90.f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter'}))"));   // Next: your partner
			if (Before < 90.5f && ShotClock >= 90.5f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'ArrowUp'}))"));   // Married: he walks in
			if (Before < 92.f && ShotClock >= 92.f) Shot(TEXT("NewGame_PartnerWalking"));
			if (Before < 95.5f && ShotClock >= 95.5f) Shot(TEXT("NewGame_Partner"));
			if (Before < 96.5f && ShotClock >= 96.5f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter'}))"));   // Next: your airline
			// the airline founded on the stage (no game form after Start game): Regional, a name typed (code and callsign follow it), your name
			if (Before < 97.5f && ShotClock >= 97.5f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'ArrowDown'}))"));
			if (Before < 98.f && ShotClock >= 98.f) Js(TEXT("(function(){ function put(f, v){ var e = document.querySelector('.wy [data-f=' + f + ']'); if (e) { e.value = v; e.dispatchEvent(new Event('input', {bubbles: true})); } } put('name', 'Aurora Atlantic Express'); put('pilot', 'Simon Test'); })()"));
			if (Before < 99.5f && ShotClock >= 99.5f) Shot(TEXT("NewGame_Airline"));
			if (Before < 100.5f && ShotClock >= 100.5f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter'}))"));   // Next: the difficulty
			if (Before < 101.5f && ShotClock >= 101.5f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'ArrowDown'}))"));   // Hard
			if (Before < 103.f && ShotClock >= 103.f) Shot(TEXT("NewGame_Difficulty"));
			if (Before < 104.f && ShotClock >= 104.f) Js(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter'}))"));   // Start game: the loading screen, the airline founded unseen
			if (Before < 106.f && ShotClock >= 106.f) Shot(TEXT("NewGame_Loading"));
			if (Before < 110.f && ShotClock >= 110.f) Shot(TEXT("NewGame_Loading2"));
			if (Before < 114.f && ShotClock >= 114.f) Shot(TEXT("NewGame_Loading3"));
			if (Before < 124.f && ShotClock >= 124.f) Js(TEXT("(function(){ var f = document.querySelector('.game-frame'); var c = f && f.contentWindow; if (c) ue.adp.log('NEWGAME airline=' + c.eval('JSON.stringify((function(){var x = company(); return x ? {n: x.name, i: x.icao, c: x.callsign, h: x.hub, k: x.kind, b: Math.round(x.balance)} : null})())') + ' pilot=' + c.eval('myPilot().name')); })()"));
			if (Before < 125.f && ShotClock >= 125.f) Shot(TEXT("NewGame_OnIntoTheGame"));
			if (Before < 127.f && ShotClock >= 127.f) ADP_SHOT_EXIT();
		}
}

// -UIShot: the jetway panel, the cameras, the maps and the update screens
void AADPHUD::TickShotsScreens(float Dt, const float Before, float& ShotClock)
{
		// -UIPlanView=x,y,z,lx,ly,lz[;x,y,z,lx,ly,lz...]: pictures from points in the terminal plan's metres (x east, y up,
		// z north), each looking at its l-point - one picture per view (PlanView_0, _1, ...), then out
		{
			FString PlanViews;
			if (FParse::Value(FCommandLine::Get(), TEXT("UIPlanView="), PlanViews, false))
			{
				TArray<FString> V; PlanViews.ParseIntoArray(V, TEXT(";"));
				for (int32 i = 0; i < V.Num(); ++i)
				{
					const float T0 = 42.f + i * 4.f;
					if (Before < T0 && ShotClock >= T0) PlanExec(GetOwningPlayerController(), i);
					TArray<FString> C; V[i].ParseIntoArray(C, TEXT(","));
					if (C.Num() < 6) continue;
					auto F = [&C](int32 k) { return FCString::Atof(*C[k]); };
					// (-PlanHour=19.3 -PlanDay=250: another time of day, e.g. a low evening sun)
					if (Before < 40.f && ShotClock >= 40.f && i == 0)
					{
						float Hr = 14.f; int32 Dy = 172; FParse::Value(FCommandLine::Get(), TEXT("PlanHour="), Hr); FParse::Value(FCommandLine::Get(), TEXT("PlanDay="), Dy);
						if (bGame) ToggleGame(); ASunClock::DayOverride = Dy; ASunClock::HourOverride = Hr; ASunClock::Refresh(); OpenSite();
					}
					// (-CleanShots: the pictures without the airport's interface - hidden once the site is open)
					if (Before < T0 - 1.f && ShotClock >= T0 - 1.f && i == 0 && FParse::Param(FCommandLine::Get(), TEXT("CleanShots")) && !bHidden) HideUI();
					if (Before < T0 && ShotClock >= T0)
						if (APlayerController* PC = GetOwningPlayerController()) if (APawn* Me = PC->GetPawn())
						{
							const FVector From(F(0) * 100.f, -F(2) * 100.f, F(1) * 100.f), To(F(3) * 100.f, -F(5) * 100.f, F(4) * 100.f);
							if (AADPWalker* Wk = Cast<AADPWalker>(Me)) Wk->SetThirdPerson(false);   // (from the eyes: no walker in the picture)
							Me->SetActorEnableCollision(false); Me->SetActorLocation(From - FVector(0, 0, 60.f));
							if (ACharacter* Ch = Cast<ACharacter>(Me)) Ch->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
							PC->SetControlRotation((To - From).Rotation());
						}
					if (Before < T0 + 3.f && ShotClock >= T0 + 3.f) FScreenshotRequest::RequestScreenshot(*FString::Printf(TEXT("PlanView_%d"), i), true, false);
				}
				if (Before < 42.f + V.Num() * 4.f && ShotClock >= 42.f + V.Num() * 4.f) ADP_SHOT_EXIT();
			}
		}
		// -UIHmiVideo (owner, 2026-11-18): the video - walk in from the start of jetway 1 down to its console, E: up to the
		// monitor, the "+" onto the screens and buttons and clicks: DOCKING, UNDOCK, manual steps (forward, left, the cab,
		// up), AUTO DOCK - after each press the view cuts outside to the jetway moving, then back to the screen - then
		// HOME, CCTV, ALARMS, STATUS, EXIT. A June afternoon's sun. The log says "HMIVIDEO start" / "HMIVIDEO end"
		// (Tools/record_window.py records between them).
		if (FParse::Param(FCommandLine::Get(), TEXT("UIHmiVideo")))
		{
			static int32 Step = -1; static float At = 0.f, Until = 0.f; static TWeakObjectPtr<ACameraActor> Out;
			AJetwayRigs* JR = AJetwayRigs::Get(GetWorld()); AJetwayHmi* L = AJetwayHmi::Get(GetWorld());
			APlayerController* PC = GetOwningPlayerController(); ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			const float Tn = ShotClock;
			auto Next = [&](float Wait) { ++Step; At = Tn + Wait; };
			auto Outside = [&]()
			{
				FVector Ro, Dr, Mid, Fr; if (!JR || !JR->Frame(0, Ro, Dr) || !JR->CabView(0, Mid, Fr)) return;
				const FVector Dir = (Dr - Ro).GetSafeNormal2D(), Pf(-Dir.Y, Dir.X, 0.f);
				const FVector Side = FVector::DotProduct(Pf, FVector(-Fr.Y, Fr.X, 0.f)) >= 0.f ? Pf : -Pf;
				const FVector M = (Ro + Mid) * 0.5f;
				const FVector Eye = Mid + Side * 1900.f - Dir * 900.f + FVector(0, 0, 250.f), Look = Mid * 0.7f + M * 0.3f + FVector(0, 0, -120.f);
				if (!Out.IsValid()) Out = GetWorld()->SpawnActor<ACameraActor>(Eye, (Look - Eye).Rotation());
				if (Out.IsValid()) { Out->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation()); Out->GetCameraComponent()->SetConstraintAspectRatio(false); Out->GetCameraComponent()->SetFieldOfView(62.f); PC->SetViewTarget(Out.Get()); }
			};
			auto HmiInside = [&]() { if (HmiCam.IsValid()) PC->SetViewTarget(HmiCam.Get()); };
			if (Step == -1 && Tn >= 40.f)
			{
				if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 15.f; ASunClock::Refresh(); AJetwayRigs::Speed = 1.f;
				if (!bHidden) HideUI();   // (the picture only: the game's own buttons and map hidden)
				Step = 0; At = 46.f;
			}
			if (JR && L && PC && Me && Step >= 0 && Tn >= At && !(Step >= 4 && L->Gliding()))
			{
				FVector Mid, N, Up; FVector2D Sz; JR->ScreenView(0, Mid, N, Up, Sz);
				FVector Ro, Dr; JR->Frame(0, Ro, Dr);
				const FVector Fl = FVector(N.X, N.Y, 0.f).GetSafeNormal();
				FVector StandAt = Mid + Fl * 70.f; StandAt.Z = Me->GetActorLocation().Z;
				switch (Step)
				{
				case 0:   // at the start of the jetway: in the rotunda, at the gate's floor, looking down the tunnel
				{
					FVector P = Ro + (Dr - Ro).GetSafeNormal2D() * 250.f; FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(HmiWalk), true); Q.AddIgnoredActor(Me);
					const float FloorZ = GetWorld()->LineTraceSingleByChannel(H, FVector(P.X, P.Y, 800.f), FVector(P.X, P.Y, 300.f), ECC_Visibility, Q) ? H.ImpactPoint.Z : 600.f;
					Me->SetActorLocation(FVector(P.X, P.Y, FloorZ + Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
					PC->SetControlRotation((Mid - Me->GetActorLocation()).GetSafeNormal2D().Rotation());
					ADP_LOG(TEXT("HMIVIDEO start")); Until = Tn + 45.f; Next(1.5f); break;
				}
				case 1:   // walking down the jetway to the console
				{
					const FVector To = Mid + Fl * 70.f; const FVector D2 = FVector(To.X - Me->GetActorLocation().X, To.Y - Me->GetActorLocation().Y, 0.f);
					if (D2.Size() > 40.f && Tn < Until)
					{
						Me->AddMovementInput(D2.GetSafeNormal(), 1.f);
						const FRotator Want = D2.Rotation(); PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), FRotator(-8.f, Want.Yaw, 0.f), GetWorld()->GetDeltaSeconds(), 4.f));
						break;   // (every frame until there)
					}
					Next(0.3f); break;
				}
				case 2:   // facing the screen (the "+" where the view meets it)
					PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), (Mid - (Me->GetActorLocation() + FVector(0, 0, 64.f))).Rotation(), GetWorld()->GetDeltaSeconds(), 3.f));
					if (Tn < At + 2.2f) break;
					Next(0.f); break;
				case 3: OpenHmi(0); Next(2.6f); break;
				case 4: L->AimAt(TEXT("tab:pos")); Next(1.3f); break;
				case 5: Interact(); Next(2.f); break;
				case 6: L->AimAt(TEXT("cmd:UNDOCK")); Next(1.3f); break;
				case 7: Interact(); AJetwayRigs::Speed = 3.f; Next(0.7f); break;
				case 8: Outside(); Until = Tn + 60.f; Next(0.f); break;
				case 9: if (JR->State(0) != AJetwayRigs::EState::Parked && Tn < Until) break; AJetwayRigs::Speed = 1.f; Next(1.5f); break;
				case 10: HmiInside(); Next(1.5f); break;
				// manual steps: forward twice, left, the cab, up - each watched from outside
				case 11: case 16: case 21: case 26: case 31:
				{
					static const TCHAR* Sel[] = { TEXT("jog:FWD"), TEXT("jog:FWD"), TEXT("jog:LEFT"), TEXT("jog:CABL"), TEXT("jog:UP") };
					L->AimAt(Sel[(Step - 11) / 5]); Next(1.2f); break;
				}
				case 12: case 17: case 22: case 27: case 32: Interact(); Next(0.5f); break;
				case 13: case 18: case 23: case 28: case 33: Outside(); Next(2.6f); break;
				case 14: case 19: case 24: case 29: case 34: HmiInside(); Next(1.0f); break;
				case 15: case 20: case 25: case 30: case 35: Next(0.f); break;
				case 36: L->AimAt(TEXT("cmd:DOCK")); Next(1.3f); break;
				case 37: Interact(); AJetwayRigs::Speed = 4.f; Next(0.7f); break;
				case 38: Outside(); Until = Tn + 90.f; Next(0.f); break;
				case 39: if (JR->State(0) != AJetwayRigs::EState::Docked && Tn < Until) break; AJetwayRigs::Speed = 1.f; Next(2.f); break;
				case 40: HmiInside(); Next(2.f); break;
				case 41: L->AimAt(TEXT("tab:home")); Next(1.2f); break;
				case 42: Interact(); Next(2.2f); break;
				case 43: L->AimAt(TEXT("tab:cam")); Next(1.2f); break;
				case 44: Interact(); Next(1.6f); break;
				case 45: L->AimAt(TEXT("tab:alm")); Next(1.2f); break;
				case 46: Interact(); Next(1.6f); break;
				case 47: L->AimAt(TEXT("tab:sys")); Next(1.2f); break;
				case 48: Interact(); Next(1.6f); break;
				case 49: L->AimAt(TEXT("tab:pos")); Next(1.2f); break;
				case 50: Interact(); Next(2.f); break;
				case 51: L->AimAt(TEXT("exit")); Next(1.2f); break;
				case 52: Interact(); Next(2.5f); break;
				case 53: ADP_LOG(TEXT("HMIVIDEO end")); Next(4.f); break;
				case 54: ADP_SHOT_EXIT(); Next(100.f); break;
				default: break;
				}
			}
		}
		// -UIHmi (to-do 115): jetway 1's cab - the live HMI on the console's flat monitor from where the operator stands and
		// from further back; E: the camera up to the monitor; UNDOCK pressed on it (the move sped up); Esc. 4K pictures.
		if (FParse::Param(FCommandLine::Get(), TEXT("UIHmi")))
		{
			struct FStep { float At; TFunction<void()> Do; };
			auto Shot4K = [this](const TCHAR* N) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 3840x2160 filename=%s"), N)); };
			auto Stand = [this](float Back, float Side, float Eye)
			{
				AJetwayRigs* JR = AJetwayRigs::Get(GetWorld()); APlayerController* PC = GetOwningPlayerController(); APawn* Me = PC ? PC->GetPawn() : nullptr;
				FVector Mid, N, Up; FVector2D Sz; if (!JR || !Me || !JR->ScreenView(0, Mid, N, Up, Sz)) return;
				const FVector Fl = FVector(N.X, N.Y, 0.f).GetSafeNormal(), Sd = FVector::CrossProduct(FVector::UpVector, Fl);
				FVector At = Mid + Fl * Back + Sd * Side; At.Z = JR->Console(0).Z + 92.f;
				Me->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation((Mid - (At + FVector(0, 0, Eye))).Rotation());
			};
			const FStep HSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); AJetwayRigs::Speed = 6.f; }},
				{44.f, [&]() { Stand(70.f, 0.f, 72.f); ADP_LOG(TEXT("UIHmi: at the console")); }},
				{52.f, [&]() { Shot4K(TEXT("HMI-1-operator-view")); }},
				{54.f, [&]() { Stand(200.f, -90.f, 72.f); }},
				{58.f, [&]() { Shot4K(TEXT("HMI-2-console-in-the-cab")); }},
				{60.f, [&]() { Stand(70.f, 0.f, 72.f); }},
				{62.f, [&]() { OpenHmi(0); }},
				{68.f, [&]() { Shot4K(TEXT("HMI-3-up-close")); }},
				{68.5f, [&]() { if (AJetwayHmi* L = AJetwayHmi::Get(GetWorld())) L->PutCursor(FVector2D(0.28f, 0.97f)); }},   // (the "+" onto DOCKING)
				{69.2f, [&]() { Interact(); }},   // (E: a click under the "+")
				{70.f, [&]() { if (AJetwayHmi* L = AJetwayHmi::Get(GetWorld())) L->Command(TEXT("cmd:UNDOCK")); }},
				{73.f, [&]() { if (AJetwayHmi* L = AJetwayHmi::Get(GetWorld())) L->PutCursor(FVector2D(0.84f, 0.85f)); }},
				{74.f, [&]() { Shot4K(TEXT("HMI-4-undocking")); }},
				{78.f, [&]() { EndHmi(); }},
				{90.f, [&]() { if (AJetwayHmi* L = AJetwayHmi::Get(GetWorld())) L->Command(TEXT("cmd:DOCK")); }},
				{104.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : HSteps) if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UICctv (to-do 115 part 4): jetway 1's console up close, its CCTV page with all cameras live, then the door camera
		// full screen. 4K pictures.
		if (FParse::Param(FCommandLine::Get(), TEXT("UICctv")))
		{
			struct FStep { float At; TFunction<void()> Do; };
			auto Shot4K = [this](const TCHAR* N) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 3840x2160 filename=%s"), N)); };
			auto Stand = [this](float Back)
			{
				AJetwayRigs* JR = AJetwayRigs::Get(GetWorld()); APlayerController* PC = GetOwningPlayerController(); APawn* Me = PC ? PC->GetPawn() : nullptr;
				FVector Mid, N, Up; FVector2D Sz; if (!JR || !Me || !JR->ScreenView(0, Mid, N, Up, Sz)) return;
				const FVector Fl = FVector(N.X, N.Y, 0.f).GetSafeNormal();
				FVector At = Mid + Fl * Back; At.Z = JR->Console(0).Z + 92.f;
				Me->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation((Mid - (At + FVector(0, 0, 72.f))).Rotation());
			};
			const FStep CSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); }},
				{44.f, [&]() { Stand(70.f); }},
				{50.f, [&]() { OpenHmi(0); }},
				{55.f, [&]() { if (AJetwayHmi* L = AJetwayHmi::Get(GetWorld())) L->Command(TEXT("tab:cam")); }},
				{62.f, [&]() { Shot4K(TEXT("CCTV-1-all-cameras")); }},
				{64.f, [&]() { if (AJetwayHmi* L = AJetwayHmi::Get(GetWorld())) L->Command(TEXT("cam:1")); }},
				{68.f, [&]() { Shot4K(TEXT("CCTV-2-door-camera")); }},
				{70.f, [&]() { if (AJetwayHmi* L = AJetwayHmi::Get(GetWorld())) L->Command(TEXT("cam:0")); }},
				{74.f, [&]() { Shot4K(TEXT("CCTV-3-bogie-camera")); }},
				{76.f, [&]() { EndHmi(); }},
				{78.f, [&]() { Stand(260.f); if (APlayerController* PC = GetOwningPlayerController()) { FVector A; FRotator Ro; FString Nm; if (AJetwayRigs* JR = AJetwayRigs::Get(GetWorld())) if (JR->CamView(0, 3, A, Ro, Nm)) { if (APawn* Me = PC->GetPawn()) { const FVector Fr = Ro.Vector(); FVector At = A + Fr * 350.f; At.Z = A.Z + 60.f; Me->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics); PC->SetControlRotation((A - At - FVector(0, 0, 60.f)).Rotation()); } } } }},
				{84.f, [&]() { Shot4K(TEXT("CCTV-4-bridge-camera")); }},
				{88.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : CSteps) if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIBoxProbe=x0,x1,z0,z1,y0,y1 (plan metres): at 45 s, every drawn thing whose middle is in that box - its owner, its
		// component, its mesh and its material (to find what something seen in a picture is)
		{
			FString Pr;
			if (FParse::Value(FCommandLine::Get(), TEXT("-UIBoxProbe="), Pr, false) && Before < 45.f && ShotClock >= 45.f)
			{
				TArray<FString> V; Pr.ParseIntoArray(V, TEXT(","));
				if (V.Num() == 6)
				{
					const float X0 = FCString::Atof(*V[0]), X1 = FCString::Atof(*V[1]), Z0 = FCString::Atof(*V[2]), Z1 = FCString::Atof(*V[3]), Y0 = FCString::Atof(*V[4]), Y1 = FCString::Atof(*V[5]);
					auto In = [&](const FVector& W) { const float X = W.X / 100.f, Y = W.Z / 100.f, Z = -W.Y / 100.f; return X >= X0 && X <= X1 && Z >= Z0 && Z <= Z1 && Y >= Y0 && Y <= Y1; };
					TMap<FString, int32> Seen;
					for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
					{
						UPrimitiveComponent* C = *It; if (!C || C->GetWorld() != GetWorld() || !C->IsVisible() || !C->IsRegistered()) continue;
						const FString Mat = C->GetNumMaterials() && C->GetMaterial(0) ? C->GetMaterial(0)->GetName() : TEXT("-");
						FString Mesh = TEXT("-"); if (UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C)) if (S->GetStaticMesh()) Mesh = S->GetStaticMesh()->GetName();
						const FString Key = FString::Printf(TEXT("%s / %s / %s / %s"), C->GetOwner() ? *C->GetOwner()->GetName() : TEXT("-"), *C->GetName(), *Mesh, *Mat);
						if (UInstancedStaticMeshComponent* K = Cast<UInstancedStaticMeshComponent>(C))
						{
							for (int32 i = 0; i < K->GetInstanceCount(); ++i) { FTransform T; K->GetInstanceTransform(i, T, true); if (In(T.GetLocation())) { ++Seen.FindOrAdd(Key); const FVector W = T.GetLocation(); ADP_LOG(TEXT("UIBoxProbe: at plan x %.1f z %.1f, %.1f m up, size %s - %s"), W.X / 100.f, -W.Y / 100.f, W.Z / 100.f, *T.GetScale3D().ToString(), *Key); } }
						}
						else if (In(C->Bounds.Origin)) ++Seen.FindOrAdd(Key);
					}
					for (const TPair<FString, int32>& S : Seen) ADP_LOG(TEXT("UIBoxProbe: %d x %s"), S.Value, *S.Key);
					ADP_LOG(TEXT("UIBoxProbe: %d kinds of things in the box"), Seen.Num());
				}
			}
		}
		// -UIMapTrace: the holographic map's walls traced from the terminal as it stands (Data/holomap-walls.json), then quit
		// (Tools/release_pc.sh runs it before every release - owner, 2026-11-19)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIMapTrace")) && Before < 45.f && ShotClock >= 45.f) { ADPMapTrace::Run(GetWorld(), Plan.F2Y); ADP_SHOT_EXIT(); }
		// -UITitleRender=W,H,Folder: the title film drawn frame by frame (30 a second, one music loop: 257.16 s) into JPEGs
		// for the Bink video (Tools/make_title_bink.sh), then quit
		{
			static FString TrArg; static bool bTrRead = false, bTrOn = false; static int32 TrFrame = 0, TrW = 1920, TrH = 1080; static FString TrDir;
			static TSharedPtr<STitleBg> TrFilm; static TStrongObjectPtr<UTextureRenderTarget2D> TrRT;
			if (!bTrRead) { bTrRead = true; bTrOn = FParse::Value(FCommandLine::Get(), TEXT("-UITitleRender="), TrArg, false); if (bTrOn) { TArray<FString> V; TrArg.ParseIntoArray(V, TEXT(",")); if (V.Num() >= 3) { TrW = FCString::Atoi(*V[0]); TrH = FCString::Atoi(*V[1]); TrDir = V[2]; } } }
			if (bTrOn && ShotClock >= 20.f)
			{
				if (!TrFilm.IsValid())
				{
					TrFilm = SNew(STitleBg);
					UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
					RT->RenderTargetFormat = RTF_RGBA8; RT->bForceLinearGamma = false; RT->ClearColor = FLinearColor::Black; RT->InitAutoFormat(TrW, TrH); RT->UpdateResourceImmediate(true);
					TrRT.Reset(RT); IFileManager::Get().MakeDirectory(*TrDir, true);
					ADP_LOG(TEXT("UITitleRender: %d x %d into %s"), TrW, TrH, *TrDir);
				}
				const int32 Total = FMath::RoundToInt(257.16f * 30.f);
				for (int32 Batch = 0; Batch < 4 && TrFrame < Total; ++Batch, ++TrFrame)
				{
					TrFilm->RenderFrame(GetWorld(), TrRT.Get(), TrFrame / 30.f, 1.f / 30.f);
					TArray<FColor> Px; FTextureRenderTargetResource* Res = TrRT->GameThread_GetRenderTargetResource();
					if (!Res || !Res->ReadPixels(Px)) continue;
					for (FColor& C : Px) C.A = 255;
					IImageWrapperModule& IW = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
					TSharedPtr<IImageWrapper> J = IW.CreateImageWrapper(EImageFormat::JPEG);
					if (J.IsValid() && J->SetRaw(Px.GetData(), Px.Num() * 4, TrW, TrH, ERGBFormat::BGRA, 8))
						FFileHelper::SaveArrayToFile(J->GetCompressed(95), *FString::Printf(TEXT("%s/t%05d.jpg"), *TrDir, TrFrame + 1));
					if (TrFrame % 300 == 0) ADP_LOG(TEXT("UITitleRender: frame %d of %d"), TrFrame, Total);
				}
				if (TrFrame >= Total) { ADP_LOG(TEXT("UITitleRender: done, %d frames"), Total); ADP_SHOT_EXIT(); }
			}
		}
		// -UITablet (to-do 117): the New Game start spot outside the main hall; Tab: the tablet up into your hands; E: up close,
		// its screen open; back to your hands; Tab: away. 4K pictures.
		if (FParse::Param(FCommandLine::Get(), TEXT("UITablet")))
		{
			struct FStep { float At; TFunction<void()> Do; };
			auto Shot4K = [this](const TCHAR* N) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 3840x2160 filename=%s"), N)); };
			const FStep TSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); GoNewGameStart(); }},
				{46.f, [&]() { Shot4K(TEXT("Tablet-1-new-game-start")); }},
				{48.f, [&]() { ToggleTablet(); }},
				{52.f, [&]() { Shot4K(TEXT("Tablet-2-held")); }},
				{54.f, [&]() { ADP_LOG(TEXT("UITablet: E -> %d"), TabletUse() ? 1 : 0); }},
				{62.f, [&]() { ADP_LOG(TEXT("UITablet: screen open %d (%s)"), bDevice ? 1 : 0, *DeviceKind); Shot4K(TEXT("Tablet-3-up-close")); }},
				{65.f, [&]() { if (bDevice) DeviceDone(DeviceKind); }},
				{68.f, [&]() { Shot4K(TEXT("Tablet-4-back-in-hand")); }},
				{70.f, [&]() { ToggleTablet(); }},
				{74.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : TSteps) if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIFGToggle (to-do 111): our frame generation switched on, off and on again while the game runs - each time the log
		// says whether it is making in-between pictures; the settings put back as they were at the end
		if (FParse::Param(FCommandLine::Get(), TEXT("UIFGToggle")))
		{
			static bool bWas = false;
			auto Say = [this](const TCHAR* W) { ADP_LOG(TEXT("UIFGToggle %s: in place %d, on %d, pictures per frame %d, %.0f fps drawn"), W, ADPFrameGen::Installed() ? 1 : 0, ADPFrameGen::Enabled() ? 1 : 0, ADPFrameGen::Multiplier(), FpsSmooth); };
			if (Before < 40.f && ShotClock >= 40.f) { GConfig->GetBool(TEXT("ADP.Graphics"), TEXT("OwnFrameGen"), bWas, GGameUserSettingsIni); if (bGame) ToggleGame(); OpenSite(); }
			if (Before < 50.f && ShotClock >= 50.f) Say(TEXT("at the start"));
			if (Before < 51.f && ShotClock >= 51.f) SetOwnFrameGen(true);
			if (Before < 58.f && ShotClock >= 58.f) Say(TEXT("switched on"));
			if (Before < 59.f && ShotClock >= 59.f) SetOwnFrameGen(false);
			if (Before < 66.f && ShotClock >= 66.f) Say(TEXT("switched off"));
			if (Before < 67.f && ShotClock >= 67.f) SetOwnFrameGen(true);
			if (Before < 74.f && ShotClock >= 74.f) Say(TEXT("on again"));
			if (Before < 75.f && ShotClock >= 75.f) { SetOwnFrameGen(bWas); ADP_SHOT_EXIT(); }
		}
		// -UIProbe=x,y,z: what stands there (plan metres): every component within 60 cm, its actor and mesh, to the log
		{
			FString Pr;
			if (FParse::Value(FCommandLine::Get(), TEXT("UIProbe="), Pr, false) && Before < 44.f && ShotClock >= 44.f)
			{
				TArray<FString> C; Pr.ParseIntoArray(C, TEXT(","));
				if (C.Num() >= 3)
				{
					const FVector At(FCString::Atof(*C[0]) * 100.f, -FCString::Atof(*C[2]) * 100.f, FCString::Atof(*C[1]) * 100.f);
					TArray<FOverlapResult> O; FCollisionQueryParams Q; FCollisionObjectQueryParams Obj(FCollisionObjectQueryParams::AllObjects);
					GetWorld()->OverlapMultiByObjectType(O, At, FQuat::Identity, Obj, FCollisionShape::MakeSphere(60.f), Q);
					for (const FOverlapResult& R : O)
					{
						UPrimitiveComponent* P = R.GetComponent();
						const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(P);
						ADP_LOG(TEXT("Probe: %s / %s (%s) mesh %s"), R.GetActor() ? *R.GetActor()->GetName() : TEXT("-"), P ? *P->GetName() : TEXT("-"), P ? *P->GetClass()->GetName() : TEXT("-"), S && S->GetStaticMesh() ? *S->GetStaticMesh()->GetPathName() : TEXT("-"));
					}
					ADP_LOG(TEXT("Probe: %d things at %s"), O.Num(), *Pr);
				}
				ADP_SHOT_EXIT();
			}
		}
		// -UIUpdateSim: an update's download played out (no real download): the update screen at 20, 55 and 90 %, then
		// installing; the page logs the bar's width every tenth of a second (it must only grow, never vanish)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIUpdateSim")))
		{
			// (it starts when the menus say they are ready: in the editor's -game runs that can take a few minutes)
			static float T0 = -1.f;
			if (T0 < 0.f && bMenusReady) T0 = ShotClock + 5.f;
			const float A = T0 < 0.f ? -100.f : ShotClock - T0, B = T0 < 0.f ? -100.f : Before - T0;
			if (B < -2.f && A >= -2.f && Browser.IsValid())
				Browser->ExecuteJavascript(TEXT("(function(){var o=window.__ueUpdate;ue.adp.log('UPDSIM hook '+typeof o);window.__ueUpdate=function(){ue.adp.log('UPDSIM got '+[].slice.call(arguments).join('|'));try{o.apply(null,arguments);}catch(e){ue.adp.log('UPDSIM error '+e);}};setInterval(function(){var f=document.querySelector('.un .ln-fill');ue.adp.log('UPDSIM bar '+(f?f.style.width:'none'));},100);})();"));
			if (A >= 0.f && A < 10.f)
			{
				UpdateBusy = true;
				const float F = FMath::Clamp(A / 10.f, 0.f, 1.f);
				// (as the real one does: the first ticks before the size is known)
				UpdateFrac = A < 0.6f ? 0.f : F; UpdateSpeed = 9.4 * 1048576.0;
				UpdateStatus = FString::Printf(TEXT("Downloading the update to 0.17.16: %.0f of 1688 MB"), F * 1688.f);
			}
			if (B < 2.f && A >= 2.f) FScreenshotRequest::RequestScreenshot(TEXT("Update_20"), true, false);
			if (B < 5.5f && A >= 5.5f) FScreenshotRequest::RequestScreenshot(TEXT("Update_55"), true, false);
			if (B < 9.f && A >= 9.f) FScreenshotRequest::RequestScreenshot(TEXT("Update_90"), true, false);
			if (B < 10.f && A >= 10.f) { UpdateFrac = 1.f; UpdateStatus = TEXT("Installing the update: the game closes and starts again in a moment…"); }
			if (B < 12.f && A >= 12.f) FScreenshotRequest::RequestScreenshot(TEXT("Update_Installing"), true, false);
			if (B < 13.f && A >= 13.f) ADP_SHOT_EXIT();
		}
}

// -UIShot: the loading pictures, the passengers and pets, the gates, clouds and seasons
void AADPHUD::TickShotsLooks(float Dt, const float Before, float& ShotClock)
{
		// -UIContinueShots: the start, then Continue game clicked at 45 s: pictures every 2 s (the title, the loading screen,
		// its end, the game)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIContinueShots")))
		{
			if (Before < 45.f && ShotClock >= 45.f && Browser.IsValid()) Browser->ExecuteJavascript(TEXT("(function(){var b=document.querySelector('[data-id=\"game:continue\"]');if(b)b.click();})()"));
			if (int32(ShotClock / 2.f) != int32(Before / 2.f) && ShotClock < 100.f) FScreenshotRequest::RequestScreenshot(*FString::Printf(TEXT("Cont_%03d"), int32(ShotClock)), true, false);
			if (Before < 100.f && ShotClock >= 100.f) ADP_SHOT_EXIT();
		}
		// -UIBootShots: the game's start filmed: a picture every 2 s for 80 s (the loading screen, its end, the title)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIBootShots")))
		{
			if (int32(ShotClock / 2.f) != int32(Before / 2.f) && ShotClock < 80.f && !FParse::Param(FCommandLine::Get(), TEXT("NoBootPics"))) FScreenshotRequest::RequestScreenshot(*FString::Printf(TEXT("Boot_%03d"), int32(ShotClock)), true, false);
			// the title's smoothness: frames, the worst frame, every 5 s (with what the frame was spent on)
			{
				static int32 N = 0; static float Sum = 0.f, Worst = 0.f;
				++N; Sum += Dt; Worst = FMath::Max(Worst, Dt);
				if (Dt > 0.08f && ShotClock > 30.f) ADP_LOG(TEXT("Title hitch: %.0f ms"), Dt * 1000.f);
				if (int32(ShotClock / 5.f) != int32(Before / 5.f))
				{
					ADP_LOG(TEXT("Title perf: %.0f fps (worst frame %.0f ms), game thread %.1f ms, render %.1f ms, GPU %.1f ms, world drawn %s, menus %s"),
						N / FMath::Max(Sum, 0.001f), Worst * 1000.f, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
						GEngine && GEngine->GameViewport && !GEngine->GameViewport->bDisableWorldRendering ? TEXT("yes") : TEXT("no"), bGame ? TEXT("up") : TEXT("off"));
					N = 0; Sum = 0.f; Worst = 0.f;
				}
			}
			if (Before < 80.f && ShotClock >= 80.f) ADP_SHOT_EXIT();
		}
		// -UIEscLook: the escalators by themselves, a few pictures, then out: outside at the kerb, the pair standing in
		// front of the camera, seen from their foot
		if (FParse::Param(FCommandLine::Get(), TEXT("UIEscLook")))
		{
			static TWeakObjectPtr<AEscalatorPair> Esc;
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); OpenSite(); }
			if (Before < 42.f && ShotClock >= 42.f)
				if (APlayerController* PC = GetOwningPlayerController()) if (PC->PlayerCameraManager)
				{
					const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
					const float Yaw = PC->PlayerCameraManager->GetCameraRotation().Yaw;
					const FVector Fwd = FRotator(0.f, Yaw, 0.f).Vector();
					FVector At = Eye + Fwd * 700.f + FRotationMatrix(FRotator(0.f, Yaw, 0.f)).GetUnitAxis(EAxis::Y) * -80.f;
					FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 100.f), At - FVector(0, 0, 500.f), ECC_Visibility)) At.Z = H.ImpactPoint.Z;
					FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (AEscalatorPair* E = GetWorld()->SpawnActor<AEscalatorPair>(At, FRotator(0.f, Yaw + 90.f, 0.f), P)) { E->Build(); Esc = E; }
					PC->SetControlRotation(FRotator(8.f, Yaw, 0.f));
				}
			if (Before < 46.f && ShotClock >= 46.f) FScreenshotRequest::RequestScreenshot(TEXT("EscLook_A"), true, false);
			if (Before < 46.4f && ShotClock >= 46.4f) FScreenshotRequest::RequestScreenshot(TEXT("EscLook_B"), true, false);
			if (Before < 47.f && ShotClock >= 47.f)
				if (APlayerController* PC = GetOwningPlayerController()) if (APawn* Me = PC->GetPawn()) if (Esc.IsValid())
				{
					// beside them, looking along the slope
					const FVector O = Esc->GetActorLocation(), Up = -Esc->GetActorRightVector(), Ac = Esc->GetActorForwardVector();
					Me->SetActorLocation(O - Ac * 600.f + Up * 500.f + FVector(0, 0, 250.f));
					PC->SetControlRotation((O + Up * 700.f + FVector(0, 0, 300.f) - Me->GetActorLocation()).Rotation());
				}
			if (Before < 49.f && ShotClock >= 49.f) FScreenshotRequest::RequestScreenshot(TEXT("EscLook_Side"), true, false);
			if (Before < 50.f && ShotClock >= 50.f) ADP_SHOT_EXIT();
		}
		// -UIPaxProps: one look at the passengers' hand props (PaxProps.h, owner 2026-11-21): outside at the kerb in daylight,
		// two passengers in front of the camera - one with the phone out in both hands, one with the tablet - one picture
		// (4K with -ResX/-ResY), then out
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPaxProps")))
		{
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); OpenSite(); }
			if (Before < 42.f && ShotClock >= 42.f) ADPPaxPropsLook(GetOwningPlayerController());
			if (Before < 47.f && ShotClock >= 47.f) FScreenshotRequest::RequestScreenshot(TEXT("PaxProps"), true, false);
			if (Before < 48.f && ShotClock >= 48.f) ADP_SHOT_EXIT();
		}
		// -UIPetLook: one look at the pets' textures (owner, 2026-11-15: just a screenshot, then out): outside at the
		// kerb, every pet model side by side in front of the camera in daylight
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPetLook")))
		{
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); OpenSite(); }
			if (Before < 42.f && ShotClock >= 42.f)
				if (APlayerController* PC = GetOwningPlayerController()) if (PC->PlayerCameraManager)
				{
					const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
					const FRotator Look(0.f, PC->PlayerCameraManager->GetCameraRotation().Yaw, 0.f);
					const FVector Fwd = Look.Vector(), Right = FRotationMatrix(Look).GetUnitAxis(EAxis::Y);
					int32 i = 0;
					for (const ADPPets::FModel& M : ADPPets::All())
					{
						FVector At = Eye + Fwd * 260.f + Right * (i++ * 110.f - 55.f);
						FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 100.f), At - FVector(0, 0, 500.f), ECC_Visibility)) At.Z = H.ImpactPoint.Z;
						if (APet* P = APet::Spawn(GetWorld(), M, At, Look.Yaw + 180.f - 90.f + 35.f)) P->SitHere();
					}
					PC->SetControlRotation(FRotator(-22.f, Look.Yaw, 0.f));
				}
			if (Before < 46.f && ShotClock >= 46.f) FScreenshotRequest::RequestScreenshot(TEXT("PetLook"), true, false);
			if (Before < 47.f && ShotClock >= 47.f) ADP_SHOT_EXIT();
		}
		// -UIPetStep: the pet step with the real pets (owner, 2026-11-15): the dog walks in and sits beside her, the cat
		// chosen instead (the dog stands up and walks out, the cat walks in), the dog again, on into the game, and the
		// dog at home just outside the terminal's main entrance - sitting, then a short walk and back (-PetWanderSoon)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPetStep")))
		{
			auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(Name, true, false); };
			auto Js = [this](const TCHAR* Code) { if (Browser.IsValid()) Browser->ExecuteJavascript(Code); };
			auto Key = [&Js](const TCHAR* K) { Js(*FString::Printf(TEXT("window.dispatchEvent(new KeyboardEvent('keydown', {key: '%s'}))"), K)); };
			if (Before < 40.f && ShotClock >= 40.f) { if (!bGame) ToggleGame(); }
			if (Before < 46.f && ShotClock >= 46.f) Js(TEXT("(function(){ var u = window.ue && ue.adp; if (u && u.newgame) u.newgame(); })()"));
			if (Before < 52.f && ShotClock >= 52.f) Key(TEXT("ArrowLeft"));
			if (Before < 56.f && ShotClock >= 56.f) Key(TEXT("Enter"));            // she
			if (Before < 66.f && ShotClock >= 66.f) Key(TEXT("Enter"));            // Next: your pet
			if (Before < 67.f && ShotClock >= 67.f) { Key(TEXT("ArrowUp")); Key(TEXT("ArrowUp")); }   // Dog: the first dog walks in
			static int32 Frame = 0;
			if (ShotClock >= 67.f && ShotClock < 84.f && int32(ShotClock / 0.5f) != int32(Before / 0.5f)) Shot(*FString::Printf(TEXT("PetStep_%03d"), Frame++));
			if (Before < 75.f && ShotClock >= 75.f) Key(TEXT("ArrowDown"));        // Cat: the dog walks out, the cat walks in
			if (Before < 84.f && ShotClock >= 84.f) Key(TEXT("ArrowUp"));          // the dog again
			if (Before < 90.f && ShotClock >= 90.f) Key(TEXT("Enter"));            // your partner
			if (Before < 91.f && ShotClock >= 91.f) Key(TEXT("Enter"));            // your airline
			if (Before < 92.f && ShotClock >= 92.f) Js(TEXT("(function(){ function put(f, v){ var e = document.querySelector('.wy [data-f=' + f + ']'); if (e) { e.value = v; e.dispatchEvent(new Event('input', {bubbles: true})); } } put('name', 'Pet Test Air'); put('pilot', 'Pet Test'); })()"));
			if (Before < 93.f && ShotClock >= 93.f) Key(TEXT("Enter"));            // the difficulty
			if (Before < 94.f && ShotClock >= 94.f) Key(TEXT("Enter"));            // Start game
			if (Before < 108.f && ShotClock >= 108.f) { Js(TEXT("document.querySelectorAll('.tour, .news-pop, .modal').forEach(function(e){ e.remove(); })")); OpenSite(); }
			// at home: the camera by the pet (the player put a few metres off, looking at it)
			for (TActorIterator<APet> It(GetWorld()); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("HomePet")) || ShotClock < 112.f) continue;
				if (Before < 112.f && ShotClock >= 112.f)
				{
					const FVector P = It->GetActorLocation();
					if (APawn* Me = GetOwningPawn()) { Me->SetActorLocation(P + FVector(-450.f, 380.f, 120.f)); if (AController* C = Me->GetController()) C->SetControlRotation((P - (P + FVector(-450.f, 380.f, 170.f))).Rotation()); }
				}
				if (ShotClock >= 114.f && ShotClock < 170.f && int32(ShotClock / 1.f) != int32(Before / 1.f)) Shot(*FString::Printf(TEXT("PetHome_%03d"), int32(ShotClock)));
			}
			if (Before < 171.f && ShotClock >= 171.f) ADP_SHOT_EXIT();
		}
		// -UIGender: the concept of the new career's "who are you" screen (owner, 2026-11-12): the dark neon room with
		// the fog, she in the light and he in shadow, with the title screen's lettering over it
		if (FParse::Param(FCommandLine::Get(), TEXT("UIGender")))
		{
			auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(Name, true, false); };
			if (Before < 40.f && ShotClock >= 40.f)
			{
				if (bGame) ToggleGame();
				ASunClock::DayOverride = 172; ASunClock::HourOverride = 23.5f; ASunClock::Theme = 1; ASunClock::Refresh();
				if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) if (AActor* H = Wk->HumanActor()) H->SetActorHiddenInGame(true);
				if (TopBar.IsValid()) TopBar->SetVisibility(EVisibility::Collapsed);
				bHidden = true;   // (the airport's interface away: this is its own screen)
				ADPCharacterCreate::BuildConcept(GetWorld(), GetOwningPlayerController(), true);
				if (GEngine && GEngine->GameViewport)
					GEngine->GameViewport->AddViewportWidgetContent(
						SNew(SOverlay)
						+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(64, 56, 0, 0)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[Neon::Small(TEXT("Airport Dynasty Pro  ·  a new career"))]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)[SNew(STextBlock).Text(FText::FromString(TEXT("WHO ARE YOU?"))).Font(Neon::Face(34, 120)).ColorAndOpacity(FLinearColor::White)]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)[Neon::Small(TEXT("She, or he  ·  then make them yours"), FLinearColor(Neon::Paper.R, Neon::Paper.G, Neon::Paper.B, 0.7f))]
						]
						+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 44)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 300, 0)[SNew(STextBlock).Text(FText::FromString(TEXT("SHE"))).Font(Neon::Face(18, 300)).ColorAndOpacity(Neon::Pink)]
							+ SHorizontalBox::Slot().AutoWidth().Padding(300, 0, 0, 0)[SNew(STextBlock).Text(FText::FromString(TEXT("HE"))).Font(Neon::Face(18, 300)).ColorAndOpacity(FLinearColor(Neon::Paper.R, Neon::Paper.G, Neon::Paper.B, 0.35f))]
						], 20);
			}
			// (-UIGenderHe: he chosen instead, so the other way round)
			static const bool bHe = FParse::Param(FCommandLine::Get(), TEXT("UIGenderHe"));
			if (Before < 46.f && ShotClock >= 46.f) ADPCharacterCreate::Choose(!bHe);
			if (Before < 51.f && ShotClock >= 51.f) Shot(bHe ? TEXT("Creator_He") : TEXT("Creator_She"));
			if (Before < 52.f && ShotClock >= 52.f) ADPCharacterCreate::Confirm(!bHe);
			// the transition as frames (an animation for the owner), then the creator's panel on the free side
			static int32 Frame = 0;
			if (ShotClock >= 52.f && ShotClock < 61.f && int32(ShotClock / 0.35f) != int32(Before / 0.35f)) Shot(*FString::Printf(TEXT("Creator_Anim%s_%02d"), bHe ? TEXT("He") : TEXT("She"), Frame++));
			if (Before < 62.f && ShotClock >= 62.f && GEngine && GEngine->GameViewport)
			{
				const bool bRight = ADPCharacterCreate::UiOnRight();
				TSharedRef<SVerticalBox> Bars = SNew(SVerticalBox);
				const TCHAR* Parts[] = {TEXT("Face"), TEXT("Skin"), TEXT("Body"), TEXT("Height"), TEXT("Hair"), TEXT("Clothes")};
				for (int32 i = 0; i < 6; ++i) Bars->AddSlot().AutoHeight().Padding(0, 0, 0, 6)[Neon::Bar(Parts[i], []() {}, i == 0)];
				GEngine->GameViewport->AddViewportWidgetContent(
					SNew(SOverlay)
					+ SOverlay::Slot().HAlign(bRight ? HAlign_Right : HAlign_Left).VAlign(VAlign_Center).Padding(bRight ? 0 : 96, 0, bRight ? 96 : 0, 0)
					[
						SNew(SBox).WidthOverride(360)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[Neon::Small(TEXT("Make them yours"))]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 16)[SNew(STextBlock).Text(FText::FromString(TEXT("YOUR LOOKS"))).Font(Neon::Face(28, 120)).ColorAndOpacity(FLinearColor::White)]
							+ SVerticalBox::Slot().AutoHeight()[Bars]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[Neon::Small(TEXT("Then: your pet  ·  your partner"), FLinearColor(Neon::Paper.R, Neon::Paper.G, Neon::Paper.B, 0.6f))]
						]
					], 21);
			}
			if (Before < 64.f && ShotClock >= 64.f) Shot(bHe ? TEXT("Creator_AfterHe") : TEXT("Creator_AfterShe"));
			if (Before < 65.f && ShotClock >= 65.f) ADP_SHOT_EXIT();
		}
		// -UIGate: you at gate 4's window (from behind inside, towards your face from the apron), then walking out the
		// jetway (from behind inside it, and from outside through its glass), summer afternoon light (owner, 2026-11-12)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIGate")))
		{
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			static TWeakObjectPtr<ACameraActor> Cam;
			auto Outside = [this](const FVector& PlanAt, const FVector& PlanLook)
			{
				APlayerController* PC = GetOwningPlayerController(); if (!PC) return;
				const FVector At = FTerminalPlan::ToWorld(PlanAt.X, PlanAt.Y, PlanAt.Z), To = FTerminalPlan::ToWorld(PlanLook.X, PlanLook.Y, PlanLook.Z);
				if (!Cam.IsValid()) Cam = GetWorld()->SpawnActor<ACameraActor>(At, (To - At).Rotation());
				else Cam->SetActorLocationAndRotation(At, (To - At).Rotation());
				if (Cam.IsValid()) { Cam->GetCameraComponent()->SetConstraintAspectRatio(false); Cam->GetCameraComponent()->SetFieldOfView(55.f); PC->SetViewTarget(Cam.Get()); }
			};
			auto Back = [this]() { if (APlayerController* PC = GetOwningPlayerController()) if (APawn* Me = GetOwningPawn()) PC->SetViewTarget(Me); };
			const float F2 = Plan.F2Y;
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 15.f; ASunClock::Theme = 1; ASunClock::Refresh(); GoTo(FVector(186.f, F2, 79.4f), FVector(186.f, F2 + 1.6f, 95.f)); if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(true); }
			if (Before < 46.f && ShotClock >= 46.f) Shot(TEXT("Gate_Inside"));
			if (Before < 47.f && ShotClock >= 47.f) Outside(FVector(186.f, F2 + 1.7f, 89.f), FVector(186.f, F2 + 1.4f, 80.f));
			if (Before < 50.f && ShotClock >= 50.f) Shot(TEXT("Gate_Outside"));
			if (Before < 51.f && ShotClock >= 51.f) { Back(); GoTo(FVector(191.05f, F2, 79.f), FVector(191.05f, F2 + 1.6f, 100.f)); }
			if (ShotClock >= 53.f && ShotClock < 58.f) if (APawn* Me = GetOwningPawn()) Me->AddMovementInput(Me->GetActorForwardVector(), 1.f);
			if (Before < 57.f && ShotClock >= 57.f) Shot(TEXT("Jetway_Inside"));
			if (Before < 58.5f && ShotClock >= 58.5f) if (APawn* Me = GetOwningPawn()) { const FVector P = Me->GetActorLocation(); Outside(FVector(P.X / 100.f + 7.f, P.Z / 100.f + 0.9f, -P.Y / 100.f + 1.5f), FVector(P.X / 100.f, P.Z / 100.f + 0.3f, -P.Y / 100.f)); }
			if (Before < 61.5f && ShotClock >= 61.5f) Shot(TEXT("Jetway_Outside"));
			if (Before < 62.5f && ShotClock >= 62.5f) { Back(); if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(false); ASunClock::DayOverride = -1; ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < 63.5f && ShotClock >= 63.5f) ADP_SHOT_EXIT();
		}
		// -UIClouds: from above the clouds (owner, 2026-11-12): broken cover, the low sun on the cloud tops, then daylight
		if (FParse::Param(FCommandLine::Get(), TEXT("UIClouds")))
		{
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			auto Up = [this]()
			{
				if (APawn* Me = GetOwningPawn())
				{
					if (ACharacter* Ch = Cast<ACharacter>(Me)) Ch->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
					Me->TeleportTo(FTerminalPlan::ToWorld(200.f, 15400.f, 600.f), FRotator(0.f, -20.f, 0.f));   // (the cloud layer's top is at 15 km)
					if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(-14.f, -20.f, 0.f));
				}
			};
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 22.6f; ASunClock::Theme = 1; ASunClock::Refresh(); Up(); }
			if (Before < 44.f && ShotClock >= 44.f) Up();
			if (Before < 50.f && ShotClock >= 50.f) Shot(TEXT("Clouds_Sunset"));
			if (Before < 51.f && ShotClock >= 51.f) { ASunClock::HourOverride = 13.f; ASunClock::Refresh(); Up(); }
			if (Before < 57.f && ShotClock >= 57.f) Shot(TEXT("Clouds_Day"));
			if (Before < 58.f && ShotClock >= 58.f) { ASunClock::DayOverride = -1; ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < 59.f && ShotClock >= 59.f) ADP_SHOT_EXIT();
		}
		// -UISeason: the time of year (Settings): on the apron at noon in clear weather, 21 December then 21 June, a
		// picture of each (the sun low and long shadows, then high), the real date put back; the log has the sun's height
		if (FParse::Param(FCommandLine::Get(), TEXT("UISeason")))
		{
			auto Shot = [this](const TCHAR* Name) { if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), Name)); };
			auto Height = [this](const TCHAR* Label) { double El = 0, Az = 0; const int32 Y = FDateTime::UtcNow().GetYear(); ASunClock::SunAt(FDateTime(Y, FMath::Max(ASunClock::Month, 1), FMath::Max(ASunClock::Day, 1), 12), 63.452335, -18.710348, El, Az); ADP_LOG(TEXT("UISeason %s: %s, the sun %.1f deg up at noon"), Label, *ASunClock::DateName(), El); };
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::HourOverride = 12.f; ASunClock::Theme = 0; ASunClock::Refresh(); GoApron(); }
			if (Before < 46.f && ShotClock >= 46.f) { ASunClock::SetDate(12, 21); Height(TEXT("winter")); }
			if (Before < 52.f && ShotClock >= 52.f) Shot(TEXT("Season_Dec21"));
			if (Before < 54.f && ShotClock >= 54.f) { ASunClock::SetDate(6, 21); Height(TEXT("summer")); }
			if (Before < 60.f && ShotClock >= 60.f) Shot(TEXT("Season_Jun21"));
			if (Before < 62.f && ShotClock >= 62.f) { ASunClock::SetDate(0, 0); ASunClock::HourOverride = -1.f; ASunClock::Refresh(); }
			if (Before < 64.f && ShotClock >= 64.f) ADP_SHOT_EXIT();
		}
		// -UIDrive: a test drive in fire truck 1: in, out of the bay through its door, a turn, the driver's view, braking, out
		if (FParse::Param(FCommandLine::Get(), TEXT("UIDrive")))
		{
			auto Sun = [](float H, int32 Day = -1) { ASunClock::DayOverride = Day; ASunClock::HourOverride = H; ASunClock::Theme = 1; ASunClock::Refresh(); };
			auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(Name, false, false); };
			auto Truck = [this]() -> AFireTruck* { if (AFireTruck* T = Cast<AFireTruck>(GetOwningPawn())) return T; for (const TWeakObjectPtr<AFireTruck>& T : AFireTruck::All) if (T.IsValid()) return T.Get(); return nullptr; };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep DSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); Sun(13.f, 172); GoFireStation(2); }},
				{46.f, [&]() { Shot(TEXT("Drive_Walker_Bay")); if (APlayerController* P = GetOwningPlayerController()) if (P->PlayerCameraManager) ADP_LOG(TEXT("UIDrive: walker camera at %s"), *P->PlayerCameraManager->GetCameraLocation().ToString()); }},
				{45.f, [&]() { if (AFireTruck* T = Truck()) if (APawn* Me = GetOwningPawn()) { const FVector At = T->DoorSpot(); Me->TeleportTo(At, FRotator(0.f, (T->GetActorLocation() - At).Rotation().Yaw, 0.f)); if (GetOwningPlayerController()) GetOwningPlayerController()->SetControlRotation(FRotator(-5.f, (T->GetActorLocation() - At).Rotation().Yaw, 0.f)); } }},
				{46.5f, [&]() { Shot(TEXT("Drive_Before")); }},
				// (this test only: just washed - beads all over - to see them blown off as it gathers speed)
				{46.6f, [&]() { if (AFireTruck* T = Truck()) for (float& B : T->Beads) B = 1.f; }},
				// (the bay doors only by their button now: pressed at the door, within 25 m of the station)
				{46.7f, [&]() { ADP_LOG(TEXT("UIDrive: near the station %d, the bay doors sent up (their panels)"), bNearStation ? 1 : 0); AFireStationDoors::CommandAll(true); }},
				// (the ground in front of the bays: what's there and how high, plan y 10 (in the hall) to 45 (out on the forecourt))
				{46.8f, [&]() { for (const float Py : {10.f, 18.f, 22.f, 26.f, 30.f, 38.f, 45.f}) { FHitResult H; const FVector A = FTerminalPlan::ToWorld(-1199.5f, 3.f, Py), B2 = FTerminalPlan::ToWorld(-1199.5f, -30.f, Py);
					FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPGroundProbe), true); for (const TWeakObjectPtr<AFireTruck>& T : AFireTruck::All) if (T.IsValid()) Q.AddIgnoredActor(T.Get()); if (GetOwningPawn()) Q.AddIgnoredActor(GetOwningPawn());
					if (GetWorld()->LineTraceSingleByChannel(H, A, B2, ECC_Visibility, Q)) { const ABabylonModel* Bm = Cast<ABabylonModel>(H.GetActor()); ADP_LOG(TEXT("UIDrive: ground at plan y %.0f: %.3f m on %s %s"), Py, H.ImpactPoint.Z / 100.f, Bm ? *Bm->Model : (H.GetActor() ? *H.GetActor()->GetName() : TEXT("-")), Bm ? *Bm->NodeAt(H.GetComponent(), H.Item) : TEXT("")); } } }},
				// (-DriveThird: from behind yourself, getting in and out with E itself, as you press it)
				{44.f, [&]() { if (FParse::Param(FCommandLine::Get(), TEXT("DriveThird"))) if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(true); }},
				{47.f, [&]() { if (FParse::Param(FCommandLine::Get(), TEXT("DriveThird"))) { Interact(); if (AFireTruck* T = Truck()) { ADP_LOG(TEXT("UIDrive: E pressed from third person, truck %s"), T->IsDriven() ? TEXT("taken") : TEXT("NOT taken")); T->SetView(true); } } else if (AFireTruck* T = Truck()) { T->Enter(GetOwningPawn()); T->SetView(true); } }},
				{47.3f, [&]() { Shot(TEXT("Drive_Walk")); }},
				{47.6f, [&]() { Shot(TEXT("Drive_Climb1")); }},
				{48.0f, [&]() { Shot(TEXT("Drive_Handle")); }},
				{48.2f, [&]() { Shot(TEXT("Drive_Climb2")); }},
				{48.8f, [&]() { Shot(TEXT("Drive_Climb3")); }},
				{49.4f, [&]() { Shot(TEXT("Drive_Climb4")); }},
				{50.0f, [&]() { Shot(TEXT("Drive_Climb5")); }},
				{50.85f, [&]() { Shot(TEXT("Drive_In_Bay")); }},
				// out of the bay onto the forecourt and along the road made for it (ROAD-FIRE-APRON) toward the apron
				{52.f, [&]() { if (AFireTruck* T = Truck()) { const FVector2D S(T->GetActorLocation().X / 100.0, -T->GetActorLocation().Y / 100.0);
					T->SetTestRoute({S, FVector2D(S.X, 26.0), FVector2D(-1205.0, 40.0), FVector2D(-1205.0, 190.0), FVector2D(-1190.0, 196.0), FVector2D(-420.0, 196.0), FVector2D(-230.0, 196.0)}, FParse::Param(FCommandLine::Get(), TEXT("DriveFast")) ? 140.f : 30.f); } }},   // (the walk and the climb take about 5 s)
				{53.f, [&]() { Shot(TEXT("Drive_T53")); }},
				{54.f, [&]() { if (FParse::Param(FCommandLine::Get(), TEXT("DriveThird"))) if (AFireTruck* T = Truck()) { T->PressView(); ADP_LOG(TEXT("UIDrive: V pressed, view step %d (0 cab, 1 close, 2 far)"), T->ViewStep()); } }},
				{55.f, [&]() { Shot(TEXT("Drive_T55")); }},
				{56.f, [&]() { if (FParse::Param(FCommandLine::Get(), TEXT("DriveThird"))) if (AFireTruck* T = Truck()) { T->PressView(); ADP_LOG(TEXT("UIDrive: V pressed, view step %d"), T->ViewStep()); } }},
				{57.f, [&]() { Shot(TEXT("Drive_T57")); }},
				{60.f, [&]() { Shot(TEXT("Drive_Out")); }},
				{60.5f, [&]() { if (AFireTruck* T = Truck()) { T->SetTestTurn(2); T->SetView(false); } }},
				{60.9f, [&]() { Shot(TEXT("Drive_Indicator_Stalk")); if (AFireTruck* T = Truck()) T->SetView(true); }},
				{61.f, [&]() { if (AFireTruck* T = Truck()) T->ToggleSiren(); }},
				{67.f, [&]() { Shot(TEXT("Drive_Turn")); }},
				{69.5f, [&]() { if (AFireTruck* T = Truck()) ADP_LOG(TEXT("UIDrive: indicator now %d (0 = off)"), T->TurnState()); }},
				{68.f, [&]() { if (AFireTruck* T = Truck()) T->SetView(false); }},
				{72.f, [&]() { Shot(TEXT("Drive_Cab")); }},
				{73.f, [&]() { if (AFireTruck* T = Truck()) { T->SetTestInput(0.f, 1.f, 0.f); T->SetView(true); } }},
				{75.f, [&]() { if (AFireTruck* T = Truck()) T->SetTestInput(0.f, 1.f, 0.f); }},
				{76.f, [&]() { Sun(23.f, 172); if (AFireTruck* T = Truck()) T->SetTestLights(true, true); }},
				{78.4f, [&]() { Shot(TEXT("Drive_Night_Lights")); }},
				{78.6f, [&]() { Shot(TEXT("Drive_Night_Lights2")); }},
				{77.5f, [&]() { Shot(TEXT("Drive_Reversing")); if (AFireTruck* T = Truck()) { ADP_LOG(TEXT("UIDrive: reversing at %.1f km/h"), T->SpeedKmh()); T->SetTestInput(0.f, 0.f, 0.f); } }},
				{79.f, [&]() { Shot(TEXT("Drive_Stopped")); if (AFireTruck* T = Truck()) ADP_LOG(TEXT("UIDrive: stopped at %.1f km/h"), T->SpeedKmh()); }},
				{79.6f, [&]() { if (AFireTruck* T = Truck()) T->SetView(FParse::Param(FCommandLine::Get(), TEXT("DriveThird"))); }},
				{79.9f, [&]() { Shot(TEXT("Drive_Night_Cab")); }},
				{80.f, [&]() { if (AFireTruck* T = Truck()) { if (T->SirenOn()) T->ToggleSiren(); T->SetTestLights(false, false); if (FParse::Param(FCommandLine::Get(), TEXT("DriveThird"))) Interact(); else T->Exit(); } }},
				{80.8f, [&]() { Shot(TEXT("Drive_Out1")); }},
				{81.8f, [&]() { Shot(TEXT("Drive_Out2")); }},
				{82.8f, [&]() { Shot(TEXT("Drive_Out3")); }},
				{84.f, [&]() { Shot(TEXT("Drive_Out_Of_Truck")); if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) ADP_LOG(TEXT("UIDrive: out, walking in %s"), Wk->IsThirdPerson() ? TEXT("third person") : TEXT("first person")); }},
				{85.f, [&]() { AFireStationDoors::bTestOpen = true; GoFireStation(0); }},
				{92.f, [&]() { Shot(TEXT("Drive_Doors_Open")); GoFireStation(2); }},
				{98.f, [&]() { Shot(TEXT("Drive_Doors_Open_Inside")); }},
				{100.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : DSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
			if (ShotClock > 47.f && ShotClock < 80.f && FMath::Fmod(ShotClock, 1.f) < FMath::Fmod(Before, 1.f))
				if (AFireTruck* T = Truck()) ADP_LOG(TEXT("UIDrive: %.0f s, %.1f km/h at %s, turning %.2f deg/s; gauges: speed %.0f deg, revs %.0f deg, temp %.0f deg; beads %.2f, dirt %.2f"), ShotClock, T->SpeedKmh(), *T->GetActorLocation().ToString(), T->TurnRate(), T->NeedleNow(0), T->NeedleNow(1), T->NeedleNow(2), T->Beads[2], T->DirtZone[2]);
		}
}

// -UIShot: the hoses, the seats, the speed and the roads (true: nothing more this frame)
bool AADPHUD::TickShotsDrives(float Dt, const float Before, float& ShotClock)
{
		// -UIHose: in daylight, a very dirty fire truck put out on the forecourt (for this test only); the hose's gun taken from
		// its wall mount (the arm reaching), the truck washed (the dirt running off), seen from your eyes and from behind,
		// the hose laid out from the coil, E away from the mount doing nothing, and the gun hung back up at the mount.
		// -UIVideo: the washing also as frames for a film (Saved/Screenshots/.../Vid_*)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIHose")))
		{
			auto Shot = [](const TCHAR* Name) { if (!FParse::Param(FCommandLine::Get(), TEXT("UIVideo"))) FScreenshotRequest::RequestScreenshot(Name, false, false); };
			static TWeakObjectPtr<AFireTruck> Dirty;
			static float BaseYaw = 0.f;
			static float WashH = -1.f;
			auto Dirt = [&](const TCHAR* When) { if (AFireTruck* T = Dirty.Get()) { FString S; for (float Z : T->DirtZone) S += FString::Printf(TEXT(" %.2f"), Z); ADP_LOG(TEXT("UIHose %s: truck dirt%s"), When, *S); } };
			auto Face = [this](const FVector& At, float Yaw, float Pitch) { if (APawn* Me = GetOwningPawn()) { Me->TeleportTo(At, FRotator(0.f, Yaw, 0.f)); if (APlayerController* P = GetOwningPlayerController()) P->SetControlRotation(FRotator(Pitch, Yaw, 0.f)); } };
			auto Out = []() { AWashHose* H = AWashHose::First(); return H ? (H->HookSpot() - H->HookAt()).GetSafeNormal2D() : FVector::ForwardVector; };
			auto Third = [this](bool bOn) { if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(bOn); };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep HSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::Theme = 1; GoFireStation(2); Third(false);
					float BestH = 13.f, BestS = -9.f; const FVector O = Out();
					for (float Hr = 5.f; Hr <= 22.f; Hr += 0.5f)
					{
						ASunClock::HourOverride = Hr; ASunClock::Refresh();
						for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
						{
							const FVector ToSun = -It->GetActorForwardVector();
							const float Sc = FVector::DotProduct(ToSun.GetSafeNormal2D(), -O) + (ToSun.Z > 0.42f ? 0.f : -5.f);   // (behind you as you face the truck, high enough that the station's shadow stays short)
							if (Sc > BestS) { BestS = Sc; BestH = Hr; }
							break;
						}
					}
					ASunClock::HourOverride = BestH; ASunClock::Refresh(); if (APlayerController* P = GetOwningPlayerController()) P->ConsoleCommand(TEXT("r.MotionBlurQuality 0"));
					ADP_LOG(TEXT("UIHose: %.1f h, the sun on the forecourt (score %.2f)"), BestH, BestS); }},
				// the dirty truck: 10 m out in front of the hose, alongside the wall
				{42.f, [&]() { if (AWashHose* H = AWashHose::First()) { const FVector O = Out(); const FVector At = FVector(H->HookAt().X, H->HookAt().Y, H->HookAt().Z - 100.f) + O * 1500.f;
					FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (AFireTruck* T = GetWorld()->SpawnActor<AFireTruck>(At, FRotator(0.f, O.Rotation().Yaw, 0.f), Sp)) { if (T->Setup(TEXT("Firetruck1"))) { T->SetDirt(2.f); Dirty = T; ADP_LOG(TEXT("UIHose: a very dirty truck out on the forecourt")); } else T->Destroy(); } } }},
				{43.5f, [&]() { WashH = ASunClock::HourOverride; static float WallH = -1.f; if (WallH < 0.f) { float BS = -9.f; const FVector O = Out(); for (float Hr = 5.f; Hr <= 22.f; Hr += 0.5f) { ASunClock::HourOverride = Hr; ASunClock::Refresh(); for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) { const FVector ToSun = -It->GetActorForwardVector(); const float Sc = FVector::DotProduct(ToSun.GetSafeNormal2D(), O) + (ToSun.Z > 0.2f ? 0.f : -5.f); if (Sc > BS) { BS = Sc; WallH = Hr; } break; } } }
					ASunClock::HourOverride = WallH; ASunClock::Refresh(); ADP_LOG(TEXT("UIHose: %.1f h for the wall"), WallH); }},
				{44.f, [&]() { if (AWashHose* H = AWashHose::First()) Face(H->HookSpot(), (H->HookAt() - H->HookSpot()).Rotation().Yaw, -15.f); }},
				{46.f, [&]() { Shot(TEXT("Hose_OnHook")); }},
				{47.f, [&]() { Interact(); ADP_LOG(TEXT("UIHose: E at the mount, %s"), AWashHose::Held() ? TEXT("reaching for the gun") : TEXT("NOTHING")); }},
				{47.35f, [&]() { Shot(TEXT("Hose_Reaching")); }},
				{47.75f, [&]() { Shot(TEXT("Hose_Taking")); }},
				{48.8f, [&]() { Shot(TEXT("Hose_InHand")); if (AWashHose* H = AWashHose::Held()) ADP_LOG(TEXT("UIHose: gun ready in hand %d"), H->IsReady() ? 1 : 0); }},
				// out between the wall and the truck, 4.5 m from its side, facing it
				{49.f, [&]() { if (WashH >= 0.f) { ASunClock::HourOverride = WashH; ASunClock::Refresh(); } if (AWashHose* H = AWashHose::First()) { const FVector O = Out(); BaseYaw = O.Rotation().Yaw; Face(FVector(H->HookAt().X, H->HookAt().Y, H->HookAt().Z - 20.f) + O * 1000.f, BaseYaw, -6.f); } Dirt(TEXT("before")); }},
				{49.6f, [&]() { Shot(TEXT("Hose_Dirty_Truck")); }},
				{50.f, [&]() { if (AWashHose* H = AWashHose::Held()) H->bTestSpray = true; }},
				{52.f, [&]() { Shot(TEXT("Hose_Spraying")); }},
				{56.f, [&]() { Shot(TEXT("Hose_Washing")); Dirt(TEXT("half way")); }},
				{62.f, [&]() { if (AWashHose* H = AWashHose::Held()) H->bTestSpray = false; Dirt(TEXT("after")); }},
				{63.5f, [&]() { Shot(TEXT("Hose_Washed")); }},
				// from behind: spraying again
				{64.f, [&]() { Third(true); if (AWashHose* H = AWashHose::Held()) H->bTestSpray = true; }},
				{66.f, [&]() { Shot(TEXT("Hose_Third_Person")); }},
				// the jet's reach (owner, 2026-11-14: 15 m more before it falls): held level, out across the open forecourt
				{66.3f, [&]() { if (APlayerController* P = GetOwningPlayerController()) P->SetControlRotation(FRotator(2.f, BaseYaw - 100.f, 0.f)); if (AWashHose* H = AWashHose::Held()) H->bTestSpray = true; }},
				{67.6f, [&]() { Shot(TEXT("Hose_Reach")); }},
				// and from the side, 22 m off, the whole jet in view (seen from behind it runs away from you and looks short)
				{67.8f, [&]() { if (APawn* Me = GetOwningPawn()) if (APlayerController* P = GetOwningPlayerController())
				{
					const FVector F = FRotator(0.f, BaseYaw - 100.f, 0.f).Vector(), Rt(-F.Y, F.X, 0.f);
					const FVector Mid = Me->GetActorLocation() + F * 1800.f, E = Mid + Rt * 2600.f + FVector(0, 0, 250.f);
					static TWeakObjectPtr<ACameraActor> HC; if (!HC.IsValid()) HC = GetWorld()->SpawnActor<ACameraActor>(E, (Mid - E).Rotation()); else HC->SetActorLocationAndRotation(E, (Mid - E).Rotation());
					if (HC.IsValid()) { HC->GetCameraComponent()->SetConstraintAspectRatio(false); HC->GetCameraComponent()->SetFieldOfView(75.f); P->SetViewTarget(HC.Get()); }
				} }},
				{68.6f, [&]() { Shot(TEXT("Hose_Reach_Side")); }},
				{68.9f, [&]() { if (AWashHose* H = AWashHose::Held()) H->bTestSpray = false; if (APlayerController* P = GetOwningPlayerController()) if (APawn* Me = GetOwningPawn()) P->SetViewTarget(Me); }},
				// the hose from the coil to your hand
				{69.0f, [&]() { if (APlayerController* P = GetOwningPlayerController()) P->SetControlRotation(FRotator(-25.f, BaseYaw + 150.f, 0.f)); }},
				{69.3f, [&]() { Shot(TEXT("Hose_Laid_Out")); }},
				{69.5f, [&]() { Interact(); ADP_LOG(TEXT("UIHose: E away from the mount, hose %s"), AWashHose::Held() ? TEXT("still in hand (right)") : TEXT("HUNG UP (wrong)")); }},
				{69.8f, [&]() { }},
				{70.6f, [&]() { float BS = -9.f, WH = 20.5f; const FVector O = Out(); for (float Hr = 5.f; Hr <= 22.f; Hr += 0.5f) { ASunClock::HourOverride = Hr; ASunClock::Refresh(); for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) { const FVector ToSun = -It->GetActorForwardVector(); const float Sc = FVector::DotProduct(ToSun.GetSafeNormal2D(), O) + (ToSun.Z > 0.2f ? 0.f : -5.f); if (Sc > BS) { BS = Sc; WH = Hr; } break; } } ASunClock::HourOverride = WH; ASunClock::Refresh(); }},
				{70.f, [&]() { if (AWashHose* H = AWashHose::First()) Face(H->HookSpot(), (H->HookAt() - H->HookSpot()).Rotation().Yaw, -10.f); }},
				{71.f, [&]() { Interact(); ADP_LOG(TEXT("UIHose: E at the mount again")); }},
				{71.35f, [&]() { Shot(TEXT("Hose_Hanging_Up")); }},
				{73.f, [&]() { Shot(TEXT("Hose_Hung_Up")); ADP_LOG(TEXT("UIHose: hose %s"), AWashHose::Held() ? TEXT("STILL in hand") : TEXT("hung up")); }},
				// a hangar's hose, on its inside wall by the big doors
				{73.5f, [&]() { TArray<AWashHose*> L = AWashHose::All(); ADP_LOG(TEXT("UIHose: %d hoses in all"), L.Num()); if (L.Num() > 1) { AWashHose* H = L[1]; const FVector Back = H->HookSpot() + (H->HookSpot() - H->HookAt()).GetSafeNormal2D() * 250.f + FVector(0, 0, 40.f); Third(false); Face(Back, (H->HookAt() - Back).Rotation().Yaw, -10.f); } }},
				{75.f, [&]() { Shot(TEXT("Hose_Hangar")); }},
				{76.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : HSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
			// sweeping the jet along the truck's side, up and down, while spraying
			const bool bSweep = (ShotClock > 50.f && ShotClock < 62.f) || (ShotClock > 64.f && ShotClock < 66.2f);
			if (bSweep) if (APlayerController* P = GetOwningPlayerController())
			{
				const float U = ShotClock - 50.f;
				P->SetControlRotation(FRotator(-4.f + 5.f * FMath::Sin(U * 2.1f), BaseYaw + 55.f * FMath::Sin(U * 0.55f), 0.f));
			}
			// the film: 20 frames a second while washing
			static float NextFrame = 0.f; static int32 Frame = 0;
			if (FParse::Param(FCommandLine::Get(), TEXT("UIVideo")) && ShotClock > 46.5f && ShotClock < 73.5f && ShotClock >= NextFrame)
			{
				NextFrame = ShotClock + 1.f / 30.f - 0.001f;   // (every frame, run at a fixed 30 a second: -benchmark -fps=30)
				FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Vid_%04d"), Frame++), false, false);
			}
		}
		// -UISit: sitting down on a gate seat and an office chair (first person, then from behind) and standing up again
		if (FParse::Param(FCommandLine::Get(), TEXT("UISit")))
		{
			auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(Name, false, false); };
			auto Go = [this](int32 I) { FVector At; float Yaw; if (ASeats::StandSpot(I, At, Yaw)) if (APawn* Me = GetOwningPawn()) { Me->TeleportTo(At, FRotator(0.f, Yaw, 0.f)); if (APlayerController* P = GetOwningPlayerController()) P->SetControlRotation(FRotator(-25.f, Yaw, 0.f)); } };
			auto Third = [this](bool bOn) { if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(bOn); };
			static int32 Pick = INDEX_NONE;
			// (-SitNear=x,z,x2,z2: the two Floor 2 seats nearest these plan points instead, e.g. in a gate's curved row)
			auto Near = [this](int32 K, int32 Else) -> int32
			{
				FString T; TArray<FString> C; if (!FParse::Value(FCommandLine::Get(), TEXT("SitNear="), T, false)) return Else;
				T.ParseIntoArray(C, TEXT(",")); if (C.Num() < 2 * K + 2) return Else;
				const FVector2D Want(FCString::Atof(*C[2 * K]) * 100.f, -FCString::Atof(*C[2 * K + 1]) * 100.f); int32 B = Else; double Bd = 1e12;
				for (int32 i = 0; i < ASeats::Count(); ++i) { FVector A, F; float H; if (!ASeats::SeatOf(i, A, F, H) || A.Z < 500.f || A.Z > 800.f) continue; const double D = FVector2D::DistSquared(FVector2D(A), Want); if (D < Bd) { Bd = D; B = i; } }
				return B;
			};
			struct FStep { float At; TFunction<void()> Do; };
			const FStep SSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Refresh(); ShowTerminal(); Third(false); }},
				{44.f, [&]() { ADP_LOG(TEXT("UISit: %d seats"), ASeats::Count()); Pick = Near(0, ASeats::Count() / 2); Go(Pick); }},
				{45.5f, [&]() { Shot(TEXT("Sit_Before")); ADP_LOG(TEXT("UISit: near a seat %d"), bNearSeat ? 1 : 0); }},
				{46.f, [&]() { Interact(); }},
				{46.45f, [&]() { Shot(TEXT("Sit_Going_Down")); }},
				{47.5f, [&]() { Shot(TEXT("Sit_Seated_Eyes")); if (APlayerController* P = GetOwningPlayerController()) { FRotator R = P->GetControlRotation(); R.Pitch = -55.f; P->SetControlRotation(R); } }},
				{48.5f, [&]() { Shot(TEXT("Sit_Looking_Down")); Third(true); if (APlayerController* P = GetOwningPlayerController()) { FRotator R = P->GetControlRotation(); R.Pitch = -15.f; R.Yaw += 160.f; P->SetControlRotation(R); } }},
				{50.f, [&]() { Shot(TEXT("Sit_Seated_Behind")); }},
				{50.5f, [&]() { Interact(); }},
				{51.0f, [&]() { Shot(TEXT("Sit_Getting_Up")); }},
				{52.5f, [&]() { Shot(TEXT("Sit_Stood_Up")); ADP_LOG(TEXT("UISit: sitting %d"), ASeats::IsSitting() ? 1 : 0); Third(false); Pick = Near(1, ASeats::Count() / 5); Go(Pick); }},
				{54.f, [&]() { Interact(); }},
				{55.5f, [&]() { Third(true); if (APlayerController* P = GetOwningPlayerController()) { FRotator R = P->GetControlRotation(); R.Pitch = -15.f; R.Yaw += 160.f; P->SetControlRotation(R); } }},
				{57.f, [&]() { Shot(TEXT("Sit_Second_Seat")); Interact(); }},
				{59.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : SSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UISpeed: a fire truck on the hangar and cargo aprons' 1.25 km straight, flat out from a standstill: its speed,
		// the distance run and the speedometer's needle each second (owner, 2026-11-14: tops out at 135 km/h)
		if (FParse::Param(FCommandLine::Get(), TEXT("UISpeed")))
		{
			static TWeakObjectPtr<AFireTruck> Fast; static FVector From = FVector::ZeroVector; static float Top = 0.f;
			if (Before < 42.f && ShotClock >= 42.f)
			{
				if (bGame) ToggleGame();
				const float Gz = AAirfield::GroundAt(-560.f, 1150.f);
				From = FVector(-56000.f, -115000.f, Gz * 100.f + 160.f);
				FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (AFireTruck* T = GetWorld()->SpawnActor<AFireTruck>(From, FRotator::ZeroRotator, Sp)) { if (T->Setup(TEXT("Firetruck1"))) Fast = T; else T->Destroy(); }
				if (APawn* Me = GetOwningPawn()) Me->TeleportTo(From + FVector(-1500.f, 600.f, 200.f), FRotator(0.f, -20.f, 0.f));
			}
			if (Before < 44.f && ShotClock >= 44.f) if (AFireTruck* T = Fast.Get()) { T->Enter(GetOwningPawn()); }
			if (Before < 50.f && ShotClock >= 50.f) if (AFireTruck* T = Fast.Get()) T->SetTestInput(1.f, 0.f, 0.f);
			if (AFireTruck* T = Fast.Get())
			{
				if (ShotClock > 50.f) Top = FMath::Max(Top, T->SpeedKmh());
				if (ShotClock > 50.f && ShotClock < 112.f && FMath::Fmod(ShotClock, 1.f) < FMath::Fmod(Before, 1.f))
					ADP_LOG(TEXT("UISpeed: %.0f s, %.1f km/h, %.0f m run, speedometer needle %.0f deg (should be %.0f)"), ShotClock - 50.f, T->SpeedKmh(), FVector::Dist2D(T->GetActorLocation(), From) / 100.f, T->NeedleNow(0), -120.f + 240.f * FMath::Min(T->SpeedKmh(), 140.f) / 140.f);
				// (the apron runs out at 1.25 km: brakes on before its end)
				if (ShotClock > 50.f && FVector::Dist2D(T->GetActorLocation(), From) > 118000.f) T->SetTestInput(0.f, 1.f, 0.f);
			}
			if (Before < 112.f && ShotClock >= 112.f) { ADP_LOG(TEXT("UISpeed: top speed %.1f km/h"), Top); ADP_SHOT_EXIT(); }
		}
		// -UIRoad (with -RoadTest; -RainyDay / -SnowDay for the weather): the road network's test road from above, from eye
		// height along it, low at the kerb and at its outer edge on the grass (owner, 2026-11-14: nothing poking through)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIRoad")) || FParse::Param(FCommandLine::Get(), TEXT("UIRoadAirport")))
		{
			auto Shot = [this](const TCHAR* Name) { int32 K = 2; FParse::Value(FCommandLine::Get(), TEXT("ShotScale="), K); if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot %d filename=%s"), FMath::Clamp(K, 1, 4), Name)); };
			static TWeakObjectPtr<ACameraActor> RCam;
			// a free camera at a plan point, h metres over our ground, looking at another
			auto View = [this](float X, float H, float Y, float LX, float LH, float LY)
			{
				APlayerController* PC = GetOwningPlayerController(); if (!PC) return;
				const FVector At = FTerminalPlan::ToWorld(X, AAirfield::GroundAt(X, Y) + H, Y), To = FTerminalPlan::ToWorld(LX, AAirfield::GroundAt(LX, LY) + LH, LY);
				if (!RCam.IsValid()) RCam = GetWorld()->SpawnActor<ACameraActor>(At, (To - At).Rotation());
				else RCam->SetActorLocationAndRotation(At, (To - At).Rotation());
				if (RCam.IsValid()) { RCam->GetCameraComponent()->SetConstraintAspectRatio(false); RCam->GetCameraComponent()->SetFieldOfView(60.f); PC->SetViewTarget(RCam.Get()); }
			};
			struct FV { const TCHAR* Name; float X, H, Y, LX, LH, LY; float Hour = 13.f; };
			// -UIRoadAirport: the airport's roads (the forecourt, its widening, the stands, the crossings, the roundabout, the
			// road back to town, the car park; day and night)
			const FV AirportViews[] = {
				{TEXT("AR_ForecourtHigh"), 75.f, 60.f, -125.f, 75.f, 0.f, -20.f},
				// the entrance from straight above, and from the pavement looking at it (owner, 2026-11-14: it must stand on the pavement)
				{TEXT("AR_EntranceTop"), 75.f, 70.f, -25.f, 75.5f, 0.f, -25.f},
				{TEXT("AR_EntranceWalk"), 40.f, 1.7f, -24.f, 75.f, 3.f, -6.f},
				// a gully grating by the terminal's kerb (x 44) and a manhole cover on its pavement (x 127)
				{TEXT("AR_Drain"), 46.5f, 0.9f, -23.6f, 44.f, 0.f, -21.85f},
				{TEXT("AR_Manhole"), 128.5f, 1.3f, -12.f, 127.f, 0.f, -14.f},
				// the rental cars on their bays and the birches along the pavement (the terminal's east end)
				{TEXT("AR_Rental"), 225.f, 14.f, -45.f, 225.f, 0.f, -8.f},
				{TEXT("AR_Pavement"), 165.f, 1.7f, -3.f, 20.f, 1.f, -16.f},
				{TEXT("AR_Stands"), 135.f, 3.0f, -14.f, 60.f, 0.5f, -6.f},
				{TEXT("AR_Crossing"), 75.f, 1.7f, -45.f, 75.f, 0.f, -10.f},
				{TEXT("AR_Widening"), 1010.f, 28.f, -85.f, 830.f, 0.f, -28.f},
				{TEXT("AR_CarPark"), 140.f, 90.f, -300.f, 140.f, 0.f, -150.f},
				{TEXT("AR_RoundaboutHigh"), -764.f, 85.f, -115.f, -764.f, 0.f, -50.f},
				{TEXT("AR_RoundaboutDrive"), -680.f, 1.3f, -48.5f, -764.f, 0.5f, -42.f},
				{TEXT("AR_BackRoad"), -640.f, 45.f, -150.f, -720.f, 0.f, -205.f},
				{TEXT("AR_NightForecourt"), 230.f, 6.f, -48.f, 0.f, 1.f, -18.f, 1.5f},
				{TEXT("AR_NightHigh"), 75.f, 60.f, -125.f, 75.f, 0.f, -20.f, 1.5f},
			};
			// -UIRoadAirport -TerminalShots: the terminal with the forecourt and the car park for the owner (2026-11-14), in the
			// afternoon sun: from high behind it (over its roof), its corners, the car park side, and eye level on the forecourt
			const FV TerminalViews[] = {
				{TEXT("TS_1_BehindHigh"), 81.f, 120.f, 300.f, 81.f, 0.f, -90.f, 15.5f},
				{TEXT("TS_2_BehindWest"), -190.f, 95.f, 250.f, 110.f, 0.f, -110.f, 15.5f},
				{TEXT("TS_3_BehindEast"), 360.f, 95.f, 250.f, 40.f, 0.f, -110.f, 15.5f},
				{TEXT("TS_4_CarParkHighEast"), 380.f, 70.f, -280.f, 70.f, 2.f, -15.f, 15.5f},
				{TEXT("TS_5_CarParkHighWest"), -200.f, 70.f, -280.f, 110.f, 2.f, -15.f, 15.5f},
				{TEXT("TS_6_LowWest"), -120.f, 1.7f, -60.f, 140.f, 5.f, -18.f, 15.5f},
				{TEXT("TS_7_LowEast"), 310.f, 1.7f, -56.f, 30.f, 5.f, -15.f, 15.5f},
				{TEXT("TS_8_LowCarPark"), 75.f, 1.7f, -120.f, 75.f, 6.f, 0.f, 15.5f},
			};
			// -UIRoadAirport -TownRoad: the road to town (the bend past 3 km, the big roundabout, the 5-7 km stretch, the town end)
			// -UIRoadAirport -RoofShots: the roof tops in the owner's zinc (2026-11-14), placed round each roof's own bounds
			// at run time (X, H, Y here: where round it - along its length 0..1, height over it in m, across 0..1 / -1 = in front)
			const FV RoofViews[] = {
				{TEXT("Roof_Wave_High"), 0.5f, 45.f, -1.6f, 0.5f, 0.f, 0.5f, 13.f},
				{TEXT("Roof_Wave_Close"), 0.3f, 10.f, -0.15f, 0.45f, 0.f, 0.4f, 13.f},
				{TEXT("Roof_Wave_End"), -0.25f, 18.f, 0.5f, 0.5f, 0.f, 0.5f, 13.f},
				{TEXT("Roof_Rental_High"), 0.5f, 40.f, -1.4f, 0.5f, 0.f, 0.5f, 13.f},
				{TEXT("Roof_Rental_Close"), 0.25f, 8.f, -0.1f, 0.45f, 0.f, 0.45f, 13.f},
				// (owner: a very close shot of each at an angle, the seams to be seen)
				{TEXT("Roof_Wave_VeryClose"), 0.42f, 3.f, 0.2f, 0.5f, 0.f, 0.32f, 13.f},
				{TEXT("Roof_Rental_VeryClose"), 0.4f, 2.5f, 0.3f, 0.5f, 0.f, 0.42f, 13.f},
			};
			// -UIRoadAirport -TownShots: the town's roads (2026-11-15): roundabout 9, Main Street from eye height and from above, its east end
			const FV TownStreetViews[] = {
				// (2026-11-15: the whole town's streets, the dealership and the villa)
				{TEXT("TW_01_WholeTown"), 4792.0f, 420.0f, -4458.8f, 5070.8f, 0.0f, -3769.1f, 13.f},
				{TEXT("TW_02_NorthLoops"), 4965.2f, 160.0f, -3707.7f, 5088.4f, 0.0f, -3403.0f, 13.f},
				{TEXT("TW_03_TownSquare"), 4940.8f, 70.0f, -3791.2f, 5018.6f, 0.0f, -3598.7f, 13.f},
				{TEXT("TW_04_SouthLoops"), 4952.2f, 170.0f, -3739.8f, 4809.6f, 0.0f, -4092.7f, 13.f},
				{TEXT("TW_05_EastLoop"), 5452.5f, 150.0f, -3792.7f, 5502.4f, 0.0f, -4130.1f, 13.f},
				{TEXT("TW_06_JunctionEye"), 4621.1f, 1.7f, -3512.7f, 4579.6f, 1.0f, -3555.6f, 13.f},
				{TEXT("TW_07_TurningCircle"), 4566.0f, 35.0f, -3266.5f, 4558.5f, 0.0f, -3220.6f, 13.f},
				{TEXT("TW_08_SchoolOneWay"), 4804.1f, 30.0f, -3875.9f, 4941.1f, 0.0f, -3951.8f, 13.f},
				{TEXT("TW_09_DealershipSpot"), 4506.6f, 1.7f, -3561.5f, 4489.0f, 4.0f, -3588.9f, 13.f},
				{TEXT("TW_10_DealershipHigh"), 4560.2f, 55.0f, -3519.6f, 4489.4f, 0.0f, -3588.0f, 13.f},
				{TEXT("TW_11_VillaSpot"), 5758.5f, 1.7f, -3650.9f, 5785.4f, 2.5f, -3627.2f, 13.f},
				{TEXT("TW_12_VillaHigh"), 5785.0f, 45.0f, -3713.4f, 5787.2f, 0.0f, -3628.0f, 13.f},
				{TEXT("TW_13_TorgEastJunction"), 5115.5f, 28.0f, -3815.2f, 5133.7f, 0.0f, -3770.3f, 13.f},
				{TEXT("TW_14_VillaRoadJunction"), 5575.2f, 28.0f, -3973.0f, 5600.1f, 0.0f, -3934.5f, 13.f},
				{TEXT("TW_15_NWCulDeSac2"), 4797.8f, 30.0f, -3453.5f, 4822.7f, 0.0f, -3415.0f, 13.f},
				{TEXT("TW_16_SkolavegurBend"), 4749.8f, 30.0f, -3825.9f, 4725.9f, 0.0f, -3769.6f, 13.f},
				{TEXT("TW_17_WestCrossingEye"), 4593.3f, 1.7f, -3581.7f, 4575.1f, 1.0f, -3557.5f, 13.f},
			};
			// -UIRoadAirport -ApronShots: his A320 on the terminal's stands (2026-11-15): the row, a nose tyre on its stop bar,
			// the main tyres on the lead-in line, one from the side, one from the gate
			const FV ApronViews[] = {
				// midday (the sun at its highest in November), then sunset, then night under the floodlight masts
				{TEXT("AP_01_StandsHigh"), 80.f, 55.f, 255.f, 80.f, 0.f, 140.f, 12.5f},
				{TEXT("AP_02_NoseGearEye"), 27.7f, 1.7f, 117.f, 19.71f, 0.6f, 125.1f, 12.5f},
				{TEXT("AP_03_NoseTyreStopBar"), 23.2f, 1.1f, 129.f, 19.71f, 0.15f, 125.1f, 12.5f},
				{TEXT("AP_04_MainGear"), 28.f, 1.3f, 142.f, 19.71f, 0.4f, 137.9f, 12.5f},
				{TEXT("AP_05_FrontQuarter"), 81.f, 3.f, 106.f, 60.57f, 3.f, 138.f, 12.5f},
				{TEXT("AP_06_FromGate4Window"), 190.f, 7.7f, 69.6f, 183.14f, 3.5f, 135.f, 12.5f},
				{TEXT("AP_07_SunsetHigh"), 80.f, 55.f, 255.f, 80.f, 0.f, 140.f, 16.22f},
				{TEXT("AP_08_SunsetFrontQuarter"), 81.f, 3.f, 106.f, 60.57f, 3.f, 138.f, 16.22f},
				{TEXT("AP_09_SunsetFromGate4Window"), 190.f, 7.7f, 69.6f, 183.14f, 3.5f, 135.f, 16.22f},
				{TEXT("AP_10_NightHigh"), 80.f, 55.f, 255.f, 80.f, 0.f, 140.f, 1.5f},
				{TEXT("AP_11_NightFromGate4Window"), 190.f, 7.7f, 69.6f, 183.14f, 3.5f, 135.f, 1.5f},
			};
			// -UIRoadAirport -GrassShots: the airfield's grass on our land and the globe's ring round the airport (2026-11-15)
			const FV GrassViews[] = {
				{TEXT("GR_01_RingHighSouth"), 0.0f, 450.0f, -3200.0f, 0.0f, 0.0f, -900.0f, 13.0f},
				{TEXT("GR_02_RoadToTownEye"), 2160.0f, 1.7f, -1430.0f, 2210.0f, 1.0f, -1200.0f, 13.0f},
				{TEXT("GR_03_RoadToTownLow"), 2100.0f, 12.0f, -1500.0f, 2400.0f, 0.0f, -1250.0f, 13.0f},
				{TEXT("GR_04_TownStreetEye"), 4593.3f, 1.7f, -3581.7f, 4575.1f, 1.0f, -3557.5f, 13.0f},
				{TEXT("GR_05_TownHigh"), 4792.0f, 420.0f, -4458.8f, 5070.8f, 0.0f, -3769.1f, 13.0f},
				{TEXT("GR_06_RingEdge"), 0.0f, 80.0f, -4700.0f, 0.0f, 0.0f, -5800.0f, 13.0f},
				{TEXT("GR_07_AirfieldToRing"), -900.0f, 35.0f, 300.0f, -1300.0f, 0.0f, -1200.0f, 13.0f},
			};
			const FV TownViews[] = {
				{TEXT("TR_1_BendHigh"), 2000.f, 160.f, -250.f, 2250.f, 0.f, -650.f, 14.f},
				{TEXT("TR_2_RoundaboutHigh"), 2217.f, 90.f, -1080.f, 2217.f, 0.f, -1168.f, 14.f},
				{TEXT("TR_3_RoundaboutDrive"), 2160.f, 1.3f, -1430.f, 2210.f, 1.f, -1200.f, 14.f},
				{TEXT("TR_4_JoinBackRoad"), 2050.f, 1.3f, -1100.f, 2200.f, 1.f, -1166.f, 14.f},
				{TEXT("TR_5_SouthDrive"), 2125.f, 1.3f, -1700.f, 2190.f, 1.f, -2100.f, 14.f},
				{TEXT("TR_6_SixKmHigh"), 2400.f, 140.f, -2450.f, 2900.f, 0.f, -2850.f, 14.f},
				{TEXT("TR_7_TownEnd"), 3700.f, 1.3f, -3140.f, 4300.f, 1.f, -3480.f, 14.f},
			};
			const FV RoadViews[] = {
				{TEXT("Road_High"), -1270.f, 25.f, 40.f, -1310.f, 0.f, 170.f},
				{TEXT("Road_Eye"),  -1268.f, 1.7f, 80.f, -1320.f, 1.f, 170.f},
				{TEXT("Road_Kerb"), -1294.f, 0.5f, 128.f, -1300.f, 0.f, 136.f},
				{TEXT("Road_Edge"), -1288.f, 1.2f, 139.f, -1296.f, 0.f, 133.f},
				{TEXT("Road_Bend"), -1345.f, 6.f, 175.f, -1312.f, 0.f, 150.f},
				// the road's end and taxiway A side by side from straight above (their colours must match)
				{TEXT("Road_Taxi"), -1325.f, 150.f, 323.f, -1325.5f, 0.f, 323.f},
				// the zebra crossing (30 m along) and the street lights, by day and at night
				{TEXT("Road_Zebra"), -1267.f, 1.7f, 80.f, -1278.f, 0.f, 97.f},
				{TEXT("Road_Lights"), -1252.f, 5.f, 58.f, -1318.f, 3.f, 185.f},
				{TEXT("Road_LampClose"), -1281.f, 7.6f, 102.f, -1279.f, 8.f, 92.f},
				// the airport sign (120 m along, for the cars driving back toward the start): from the driver's seat and close
				{TEXT("Road_Sign"), -1335.f, 1.3f, 210.f, -1322.f, 2.4f, 162.f},
				{TEXT("Road_SignClose"), -1316.f, 2.0f, 172.f, -1323.f, 2.6f, 164.f},
				{TEXT("Road_SignBack"), -1326.f, 2.2f, 152.f, -1323.f, 2.6f, 162.f},
				{TEXT("Road_Night"), -1268.f, 1.7f, 80.f, -1320.f, 1.f, 170.f, 1.5f},
				{TEXT("Road_NightHigh"), -1252.f, 14.f, 50.f, -1318.f, 0.f, 185.f, 1.5f},
			};
			if (Before < 41.f && ShotClock >= 41.f)
			{
				if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh();
				if (APlayerController* PCm = GetOwningPlayerController()) PCm->ConsoleCommand(TEXT("r.MotionBlurQuality 0"));
			}
			const FString Tag = FParse::Param(FCommandLine::Get(), TEXT("RainyDay")) ? TEXT("_Rain") : FParse::Param(FCommandLine::Get(), TEXT("SnowDay")) ? TEXT("_Snow") : TEXT("");
			const bool bAirportSet = FParse::Param(FCommandLine::Get(), TEXT("UIRoadAirport"));
			const bool bTerminalSet = FParse::Param(FCommandLine::Get(), TEXT("TerminalShots")), bTownSet = FParse::Param(FCommandLine::Get(), TEXT("TownRoad"));
			const bool bRoofSet = FParse::Param(FCommandLine::Get(), TEXT("RoofShots"));
			const bool bTownStreets = FParse::Param(FCommandLine::Get(), TEXT("TownShots"));
			const bool bApron = FParse::Param(FCommandLine::Get(), TEXT("ApronShots"));
			const bool bGrassSet = FParse::Param(FCommandLine::Get(), TEXT("GrassShots"));
			const FV* Set = bGrassSet ? GrassViews : bApron ? ApronViews : bTownStreets ? TownStreetViews : bRoofSet ? RoofViews : bTownSet ? TownViews : bTerminalSet ? TerminalViews : bAirportSet ? AirportViews : RoadViews;
			const int32 NSet = FParse::Param(FCommandLine::Get(), TEXT("GrassPerf")) ? 0 : bGrassSet ? UE_ARRAY_COUNT(GrassViews) : bApron ? UE_ARRAY_COUNT(ApronViews) : bTownStreets ? UE_ARRAY_COUNT(TownStreetViews) : bRoofSet ? UE_ARRAY_COUNT(RoofViews) : bTownSet ? UE_ARRAY_COUNT(TownViews) : bTerminalSet ? UE_ARRAY_COUNT(TerminalViews) : bAirportSet ? UE_ARRAY_COUNT(AirportViews) : UE_ARRAY_COUNT(RoadViews);
			for (int32 i = 0; i < NSet; ++i)
			{
				const float Gap = bGrassSet ? 14.f : 4.f;   // (the grass grows in round a new camera place over some seconds)
				const float T0 = 43.f + i * Gap; const FV& V = Set[i];
				FV Vw = V;
				// (the town lies ~28 m under the airport: its views' heights are from the ground under them)
				if (FString(V.Name).StartsWith(TEXT("TW_")) || FString(V.Name).StartsWith(TEXT("GR_"))) { Vw.H += ARoadNetwork::GroundAt(V.X, V.Y); Vw.LH += ARoadNetwork::GroundAt(V.LX, V.LY); }
				if (FString(V.Name).StartsWith(TEXT("Road_SignClose")) || FString(V.Name).StartsWith(TEXT("Road_SignBack")))
				{
					// at the sign itself (wherever it stands): 6 m in front of its face, a little to the road side, or 4 m behind it
					const FVector A = ARoadSigns::TestAt, F = ARoadSigns::TestFace, Rt(-F.Y, F.X, 0.0);
					const bool bBack = FString(V.Name).StartsWith(TEXT("Road_SignBack"));
					const FVector E = bBack ? A - F * 400.0 + Rt * 120.0 : A + F * 650.0 - Rt * 120.0;
					Vw.X = E.X / 100.0; Vw.Y = -E.Y / 100.0; Vw.H = bBack ? 2.2f : 2.0f;
					Vw.LX = A.X / 100.0; Vw.LY = -A.Y / 100.0; Vw.LH = 2.55f;
				}
				bool bWorldCam = false; FVector WE, WL;
				if (FString(V.Name).StartsWith(TEXT("Roof_")))
				{
					// round the roof's own world bounds (the terminal's wave top or the car rental's roof top)
					const TCHAR* Want = FString(V.Name).StartsWith(TEXT("Roof_Wave")) ? TEXT("terminal_mesh_997") : TEXT("terminal_mesh_2726");
					FBox Bx(ForceInit);
					for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It)
					{
						TArray<UInstancedStaticMeshComponent*> Ks; It->GetComponents(Ks);
						for (UInstancedStaticMeshComponent* K : Ks) if (K->GetStaticMesh() && K->GetStaticMesh()->GetName() == Want) Bx += K->Bounds.GetBox();
					}
					if (Bx.IsValid)
					{
						const bool bLongX = Bx.GetSize().X >= Bx.GetSize().Y;
						auto At = [&](float Along, float Across, float Up) {
							const FVector Mn = Bx.Min, Sz = Bx.GetSize();
							const FVector P = bLongX ? FVector(Mn.X + Sz.X * Along, Mn.Y + Sz.Y * Across, Bx.Max.Z + Up * 100.f) : FVector(Mn.X + Sz.X * Across, Mn.Y + Sz.Y * Along, Bx.Max.Z + Up * 100.f);
							return P; };
						const FVector E = At(V.X, V.Y, V.H), L = At(V.LX, V.LY, -(Bx.GetSize().Z / 100.f) * 0.5f);
						bWorldCam = true; WE = E; WL = L;
						if (Before < T0 && ShotClock >= T0) ADP_LOG(TEXT("RoofShots: %s round %s"), V.Name, *Bx.ToString());
					}
					else if (Before < T0 && ShotClock >= T0) ADP_ERROR(TEXT("RoofShots: %s not placed"), Want);
				}
				if (FString(V.Name) == TEXT("AR_Drain") || FString(V.Name) == TEXT("AR_Manhole"))
				{
					// at a placed one (wherever it is): 2 m off it, from the road side, low
					const bool bD = FString(V.Name) == TEXT("AR_Drain");
					const FVector A = bD ? ARoadNetwork::TestDrain : ARoadNetwork::TestManhole, O = bD ? ARoadNetwork::TestDrainOut : FVector(0, 1, 0);
					const FVector E = A - O * 500.0 + FVector(O.Y, -O.X, 0) * 300.0;
					Vw.X = E.X / 100.0; Vw.Y = -E.Y / 100.0; Vw.H = bD ? 2.6f : 2.2f; Vw.LX = A.X / 100.0; Vw.LY = -A.Y / 100.0; Vw.LH = 0.f;
					if (Before < T0 && ShotClock >= T0)
					{
						// what stands within 2 m of it (a check for things in the road)
						TArray<FOverlapResult> Ov; FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPRoadCheck), false);
						GetWorld()->OverlapMultiByChannel(Ov, A + FVector(0, 0, 100), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(200.f), Q);
						FString L; for (const FOverlapResult& R : Ov) if (R.GetComponent()) L += FString::Printf(TEXT(" [%s/%s]"), R.GetActor() ? *R.GetActor()->GetName() : TEXT("-"), *R.GetComponent()->GetName());
						ADP_LOG(TEXT("UIRoadAirport: %s at %s (plan %.1f, %.1f); near it:%s"), V.Name, *A.ToString(), A.X / 100.0, -A.Y / 100.0, *L);
					}
				}
				if (Before < T0 && ShotClock >= T0) { if (!bWorldCam) View(Vw.X, Vw.H, Vw.Y, Vw.LX, Vw.LH, Vw.LY);
					else if (APlayerController* PCw = GetOwningPlayerController())
					{
						if (!RCam.IsValid()) RCam = GetWorld()->SpawnActor<ACameraActor>(WE, (WL - WE).Rotation()); else RCam->SetActorLocationAndRotation(WE, (WL - WE).Rotation());
						if (RCam.IsValid()) { RCam->GetCameraComponent()->SetConstraintAspectRatio(false); RCam->GetCameraComponent()->SetFieldOfView(60.f); PCw->SetViewTarget(RCam.Get()); }
					} if (ASunClock::HourOverride != V.Hour) { ASunClock::HourOverride = V.Hour; ASunClock::Refresh(); } }
				if (Before < T0 + Gap - 1.f && ShotClock >= T0 + Gap - 1.f) Shot(*(FString(V.Name) + Tag));
			}
			// -RoadGroundProbe: the globe's ground measured under every road and car park outside the airfield (owner, 2026-11-14:
			// the road floated over the land falling toward the coast) - the camera flown from place to place so Cesium has its
			// finest tiles there, every point within 600 m of it traced to the globe only (the roads ignored), written to
			// Data/road-ground.json (and Content/Data). Run again whenever the terrain is rebuilt.
			if (FParse::Param(FCommandLine::Get(), TEXT("RoadGroundProbe")))
			{
				static TArray<FVector2D> Want; static int32 Stop = -1; static float StopAt = 0.f; static TArray<FVector> Got; static TArray<FVector2D> Stops;
				if (Want.Num() == 0 && ShotClock >= 40.f)
				{
					// every road's points every 10 m (and 6 m either side), the car parks every 10 m, outside the boundary less 70 m
					FString Text; TSharedPtr<FJsonObject> R;
					FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/roads.json")));
					FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), R);
					const FAirfieldData::FRect& B = AAirfield::Shared().Boundary;
					auto Out = [&](const FVector2D& Q) { return FMath::Min(FMath::Min(Q.X - B.X0, B.X1 - Q.X), FMath::Min(Q.Y - B.Y0, B.Y1 - Q.Y)) < 70.0; };
					if (R.IsValid())
					{
						for (const TSharedPtr<FJsonValue>& V : R->GetArrayField(TEXT("roads")))
						{
							TArray<FVector2D> P; for (const TSharedPtr<FJsonValue>& Pt : V->AsObject()->GetArrayField(TEXT("pts"))) { const auto& A = Pt->AsArray(); P.Add(FVector2D(A[0]->AsNumber(), A[1]->AsNumber())); }
							for (int32 i = 0; i + 1 < P.Num(); ++i)
							{
								const FVector2D D = P[i + 1] - P[i]; const double L = D.Size(); if (L < 0.01) continue;
								const FVector2D Nm(-D.Y / L, D.X / L);
								for (double t = 0; t < L; t += 10.0) for (const double o : {-12.0, 0.0, 12.0}) { const FVector2D Q = P[i] + D * (t / L) + Nm * o; if (Out(Q)) Want.Add(Q); }
							}
						}
						const TArray<TSharedPtr<FJsonValue>>* LJ;
						if (R->TryGetArrayField(TEXT("lots"), LJ))
							for (const TSharedPtr<FJsonValue>& V : *LJ)
							{
								const TSharedPtr<FJsonObject> O = V->AsObject();
								for (double X = O->GetNumberField(TEXT("x0")) - 10; X <= O->GetNumberField(TEXT("x1")) + 10; X += 10)
									for (double Y = O->GetNumberField(TEXT("y0")) - 10; Y <= O->GetNumberField(TEXT("y1")) + 10; Y += 10) if (Out(FVector2D(X, Y))) Want.Add(FVector2D(X, Y));
							}
					}
					// the stops: enough that every point has one within 140 m (owner, 2026-11-14: coarse tiles further off read up to 15 m wrong)
					for (const FVector2D& Q : Want) { bool bNear = false; for (const FVector2D& S : Stops) if (FVector2D::Distance(S, Q) < 140.0) bNear = true; if (!bNear) Stops.Add(Q); }   // (every point within 140 m of a stop: the terrain at its finest there)
					ADP_LOG(TEXT("RoadGroundProbe: %d points, %d stops"), Want.Num(), Stops.Num());
					Stop = 0; StopAt = ShotClock;
					if (bGame) ToggleGame();
				}
				if (Stop >= 0 && Stop < Stops.Num())
				{
					APlayerController* PC = GetOwningPlayerController();
					const FVector2D S = Stops[Stop];
					if (PC && ShotClock - StopAt < 0.1f)
					{
						static TWeakObjectPtr<ACameraActor> PCam;
						const FVector At(S.X * 100.0, -S.Y * 100.0, 6000.0);   // (60 m up: the tiles round it at their finest)
						if (!PCam.IsValid()) PCam = GetWorld()->SpawnActor<ACameraActor>(At, FRotator(-89.f, 0.f, 0.f));
						else PCam->SetActorLocationAndRotation(At, FRotator(-89.f, 0.f, 0.f));
						PC->SetViewTarget(PCam.Get());
					}
					if (ShotClock - StopAt > 5.f)
					{
						int32 Hit = 0;
						for (const FVector2D& Q : Want)
						{
							if (FVector2D::Distance(Q, S) > 160.0) continue;
							const FVector Top(Q.X * 100.0, -Q.Y * 100.0, 60000.0);
							TArray<FHitResult> Hs; FCollisionQueryParams QP(SCENE_QUERY_STAT(ADPGlobeProbe), true);
							GetWorld()->LineTraceMultiByChannel(Hs, Top, Top - FVector(0, 0, 130000.0), ECC_Visibility, QP);
							for (const FHitResult& H : Hs) if (H.GetActor() && H.GetActor()->GetClass()->GetName().StartsWith(TEXT("Cesium"))) { Got.Add(FVector(Q.X, Q.Y, H.ImpactPoint.Z / 100.0)); ++Hit; break; }
						}
						ADP_LOG(TEXT("RoadGroundProbe: stop %d/%d at %.0f, %.0f - %d points"), Stop + 1, Stops.Num(), S.X, S.Y, Hit);
						++Stop; StopAt = ShotClock;
					}
				}
				else if (Stop >= 0 && Stop == Stops.Num())
				{
					// (each point once: a later stop's sharper tiles win)
					TMap<FIntPoint, FVector> One; for (const FVector& G : Got) One.Add(FIntPoint(FMath::RoundToInt(G.X * 10), FMath::RoundToInt(G.Y * 10)), G);
					FString J = TEXT("{\"source\": \"-UIRoadAirport -RoadGroundProbe (Cesium terrain under the roads, plan m)\", \"pts\": [");
					int32 k = 0; for (const TPair<FIntPoint, FVector>& It : One) J += FString::Printf(TEXT("%s[%.1f,%.1f,%.2f]"), k++ ? TEXT(",") : TEXT(""), It.Value.X, It.Value.Y, It.Value.Z);
					J += TEXT("]}");
					FFileHelper::SaveStringToFile(J, *(FPaths::ProjectDir() / TEXT("Data/road-ground.json")));
					FFileHelper::SaveStringToFile(J, *(FPaths::ProjectContentDir() / TEXT("Data/road-ground.json")));
					ADP_LOG(TEXT("RoadGroundProbe: %d points written to Data/road-ground.json (of %d wanted)"), One.Num(), Want.Num());
					Stop = Stops.Num() + 1;
					ADP_SHOT_EXIT();
				}
				return true;
			}
			// (the town road: how far below the road the globe's own ground lies, along it - the tiles loaded by now)
			if (bTownSet && Before < 42.f && ShotClock >= 42.f)
				for (const FVector2D& Q : {FVector2D(1500, -300), FVector2D(1900, -200), FVector2D(2100, -500), FVector2D(2217, -1300), FVector2D(2130, -1800), FVector2D(2600, -2700), FVector2D(3500, -3090), FVector2D(4300, -3480)})
				{
					const FVector Top(Q.X * 100.0, -Q.Y * 100.0, 50000.0);
					TArray<FHitResult> Hs; FCollisionQueryParams QP(SCENE_QUERY_STAT(ADPGlobeProbe), true);
					GetWorld()->LineTraceMultiByChannel(Hs, Top, Top - FVector(0, 0, 100000.0), ECC_Visibility, QP);
					FString L; for (const FHitResult& H : Hs) L += FString::Printf(TEXT(" [%s %.2f m]"), H.GetActor() ? *H.GetActor()->GetClass()->GetName() : TEXT("-"), H.ImpactPoint.Z / 100.0);
					ADP_LOG(TEXT("GlobeProbe: plan %.0f, %.0f (airfield ground %.2f m):%s"), Q.X, Q.Y, AAirfield::GroundAt(Q.X, Q.Y), *L);
				}
			if (!FParse::Param(FCommandLine::Get(), TEXT("GrassPerf")))
			{ const float Per = bGrassSet ? 14.f : 4.f; if (Before < 43.f + NSet * Per + 2.f && ShotClock >= 43.f + NSet * Per + 2.f) ADP_SHOT_EXIT(); }
			// -UIRoadAirport -GrassPerf: the frame time with the grass on and off, at eye level by the road to town and high
			// over the ring (2026-11-15: is the grass - near, middle, far - cheap enough?)
			if (FParse::Param(FCommandLine::Get(), TEXT("GrassPerf")))
			{
				struct FPhase { float T; float X, H, Y, LX, LH, LY; bool bGrass; const TCHAR* Name; };
				static const FPhase Ph[] = {
					{40.f, 2160.f, 1.7f, -1430.f, 2210.f, 1.f, -1200.f, true, TEXT("eye, grass on")},
					{70.f, 2160.f, 1.7f, -1430.f, 2210.f, 1.f, -1200.f, false, TEXT("eye, grass off")},
					{100.f, 0.f, 450.f, -3200.f, 0.f, 0.f, -900.f, true, TEXT("high, grass on")},
					{130.f, 0.f, 450.f, -3200.f, 0.f, 0.f, -900.f, false, TEXT("high, grass off")},
					{160.f, 2160.f, 1.7f, -1430.f, 2210.f, 1.f, -1200.f, true, TEXT("eye again, grass on")},
					{190.f, 2160.f, 1.7f, -1430.f, 2210.f, 1.f, -1200.f, false, TEXT("eye again, grass off")},
				};
				static double Sum = 0, SumG = 0, SumR = 0, SumGpu = 0; static int32 Frames = 0;
				for (int32 p = 0; p < 6; ++p)
				{
					if (Before < Ph[p].T && ShotClock >= Ph[p].T) { ASunClock::HourOverride = 13.f; ASunClock::Refresh(); View(Ph[p].X, Ph[p].H + ARoadNetwork::GroundAt(Ph[p].X, Ph[p].Y), Ph[p].Y, Ph[p].LX, Ph[p].LH + ARoadNetwork::GroundAt(Ph[p].LX, Ph[p].LY), Ph[p].LY); AGrassField::bOn = Ph[p].bGrass; }
					if (ShotClock >= Ph[p].T + 18.f && ShotClock < Ph[p].T + 28.f)
					{ Sum += FApp::GetDeltaTime(); SumG += FPlatformTime::ToMilliseconds(GGameThreadTime); SumR += FPlatformTime::ToMilliseconds(GRenderThreadTime); SumGpu += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); ++Frames; }
					if (Before < Ph[p].T + 28.f && ShotClock >= Ph[p].T + 28.f && Frames)
					{ ADP_LOG(TEXT("GrassPerf: %s: %.1f ms a frame (%.0f fps) - game %.1f, render %.1f, GPU %.1f ms - over %d frames"), Ph[p].Name, Sum / Frames * 1000.0, Frames / Sum, SumG / Frames, SumR / Frames, SumGpu / Frames, Frames); Sum = SumG = SumR = SumGpu = 0; Frames = 0; }
					// (to-do 63: high up the grass costs ~9 ms of the game thread, not the graphics card - one frame's breakdown of
					//  the game thread into the log at each view, to see where)
					if (Before < Ph[p].T + 22.f && ShotClock >= Ph[p].T + 22.f)
						if (APlayerController* PCd = GetOwningPlayerController()) { ADP_LOG(TEXT("GrassPerf: frame breakdown, %s"), Ph[p].Name); PCd->ConsoleCommand(TEXT("stat dumpframe -ms=0.4")); }
					// (each view's picture for the owner, after its measuring: high quality PNG)
					if (Before < Ph[p].T + 28.5f && ShotClock >= Ph[p].T + 28.5f)
						if (APlayerController* PCs = GetOwningPlayerController())
						{
							FString N = FString::Printf(TEXT("GP_%d_%s"), p + 1, Ph[p].Name); N.ReplaceInline(TEXT(", "), TEXT("_")); N.ReplaceInline(TEXT(" "), TEXT("_"));
							PCs->ConsoleCommand(FString::Printf(TEXT("HighResShot 3 filename=%s"), *N));
						}
				}
				if (Before < 220.f && ShotClock >= 220.f) ADP_SHOT_EXIT();
			}
		}
	return false;
}

// -UIShot: the kiosks, the door rules, the panels and the rooms
void AADPHUD::TickShotsHalls(float Dt, const float Before, float& ShotClock)
{
		// -UIKiosk: the self check-in kiosk in the main hall from all round (owner, 2026-11-14): front, both front corners, the
		// side, the back, the screen close up, and the hall wide with it - PNG (HighResShot), at midday
		if (FParse::Param(FCommandLine::Get(), TEXT("UIKiosk")))
		{
			static TWeakObjectPtr<ACameraActor> KCam;
			// through the player's own eyes (first person: the terminal's indoor exposure as in the game), set where wanted
			auto Look = [this](const FVector& At, const FVector& To, float Fov)
			{
				APlayerController* PC = GetOwningPlayerController(); APawn* Me = GetOwningPawn(); if (!PC || !Me) return;
				if (AADPWalker* Wk = Cast<AADPWalker>(Me)) Wk->SetThirdPerson(false);
				Me->SetActorEnableCollision(false);
				const FVector Eye = Me->GetPawnViewLocation() - Me->GetActorLocation();
				Me->SetActorLocationAndRotation(At - Eye, FRotator(0.f, (To - At).Rotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation((To - At).Rotation());
				if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetFOV(Fov);
			};
			struct FK { const TCHAR* Name; float Ang, Dist, H, LookH, Fov; };
			// (angle round it from straight in front, metres out, eye height, the height looked at)
			const FK Shots[] = {
				{TEXT("Kiosk_1_Front"), 0.f, 2.4f, 1.55f, 1.0f, 55.f},
				{TEXT("Kiosk_2_FrontLeft"), -40.f, 2.4f, 1.6f, 1.0f, 55.f},
				{TEXT("Kiosk_3_FrontRight"), 40.f, 2.4f, 1.6f, 1.0f, 55.f},
				{TEXT("Kiosk_4_Side"), 90.f, 2.2f, 1.4f, 1.0f, 55.f},
				{TEXT("Kiosk_5_Back"), 160.f, 2.4f, 1.6f, 1.0f, 55.f},
				{TEXT("Kiosk_6_ScreenClose"), 8.f, 0.95f, 1.62f, 1.38f, 50.f},
				{TEXT("Kiosk_7_InTheHall"), -25.f, 9.0f, 2.2f, 1.2f, 60.f},
			};
			if (Before < 41.f && ShotClock >= 41.f) { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 12.5f; ASunClock::Refresh(); if (APlayerController* PCm = GetOwningPlayerController()) PCm->ConsoleCommand(TEXT("r.MotionBlurQuality 0")); }
			const TPair<FVector, FVector>* K = ATerminalProps::Placed.Find(TEXT("KIOSK-1"));
			for (int32 i = 0; K && i < UE_ARRAY_COUNT(Shots); ++i)
			{
				const float T0 = 43.f + i * 4.f; const FK& S = Shots[i];
				if (Before < T0 && ShotClock >= T0)
				{
					const FVector Dir = K->Value.RotateAngleAxis(S.Ang, FVector::UpVector);
					Look(K->Key + Dir * (S.Dist * 100.f) + FVector(0, 0, S.H * 100.f), K->Key + FVector(0, 0, S.LookH * 100.f), S.Fov);
				}
				if (Before < T0 + 3.f && ShotClock >= T0 + 3.f) if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=%s"), S.Name));
			}
			if (!K && Before < 43.f && ShotClock >= 43.f) ADP_ERROR(TEXT("UIKiosk: KIOSK-1 isn't placed"));
			if (Before < 43.f + UE_ARRAY_COUNT(Shots) * 4.f + 2.f && ShotClock >= 43.f + UE_ARRAY_COUNT(Shots) * 4.f + 2.f) ADP_SHOT_EXIT();
		}
		// -RoadSurfaceProbe=<road id>: what lies on top along a road's middle (the road, our land or the globe), every 10 m
		{
			FString PR; static bool bProbed = false;
			if (!bProbed && FParse::Value(FCommandLine::Get(), TEXT("RoadSurfaceProbe="), PR) && ShotClock >= 42.f)
			{
				bProbed = true;
				FString Text; TSharedPtr<FJsonObject> RJ;
				FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/roads.json")));
				FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), RJ);
				for (const TSharedPtr<FJsonValue>& V : RJ->GetArrayField(TEXT("roads")))
				{
					const TSharedPtr<FJsonObject> O = V->AsObject(); if (O->GetStringField(TEXT("id")) != PR) continue;
					TArray<FVector2D> P; for (const TSharedPtr<FJsonValue>& Q : O->GetArrayField(TEXT("pts"))) P.Add(FVector2D(Q->AsArray()[0]->AsNumber(), Q->AsArray()[1]->AsNumber()));
					double S = 0; FString Bad;
					for (int32 i = 0; i + 1 < P.Num(); ++i)
					{
						const double L = FVector2D::Distance(P[i], P[i + 1]);
						for (double t = 0; t < L; t += 10.0)
						{
							const FVector2D Q = P[i] + (P[i + 1] - P[i]) * (t / L);
							const FVector W(Q.X * 100.0, -Q.Y * 100.0, 0);
							FHitResult H; FCollisionQueryParams CQ(SCENE_QUERY_STAT(ADPProbe), true);
							if (GetWorld()->LineTraceSingleByChannel(H, W + FVector(0, 0, 500000.0), W - FVector(0, 0, 500000.0), ECC_Visibility, CQ) && H.GetActor())
							{
								const FString Who = H.GetActor()->GetClass()->GetName();
								if (!Who.Contains(TEXT("MetaRoad"))) Bad += FString::Printf(TEXT(" [%.0f m: %s/%s z %.2f]"), S + t, *Who, H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("-"), H.ImpactPoint.Z / 100.0);
							}
						}
						S += L;
					}
					ADP_LOG(TEXT("RoadSurfaceProbe %s (%.0f m): not the road on top at%s"), *PR, S, Bad.IsEmpty() ? TEXT(" none") : *Bad);
				}
			}
		}
		// -UILoadReal (to-do 32h): the neon loading screen as after Start game, with what Unreal itself loads and its progress
		if (FParse::Param(FCommandLine::Get(), TEXT("UILoadReal")))
		{
			auto Pic = [](const TCHAR* N) { FScreenshotRequest::RequestScreenshot(N, true, false); };   // (with the web overlay the loading screen is on)
			if (Before < 41.f && ShotClock >= 41.f && Browser.IsValid()) { Browser->ExecuteJavascript(TEXT("window.__ueNewGameDone && window.__ueNewGameDone('normal', 'm')")); bNewCareer = true; StartUnrealLoad(); }
			if (Before < 42.5f && ShotClock >= 42.5f) Pic(TEXT("LoadReal_1"));
			if (Before < 45.f && ShotClock >= 45.f) Pic(TEXT("LoadReal_2"));
			if (Before < 50.f && ShotClock >= 50.f) Pic(TEXT("LoadReal_3"));
			if (Before < 60.f && ShotClock >= 60.f) Pic(TEXT("LoadReal_4"));
			if (Before < 62.f && ShotClock >= 62.f) ADP_SHOT_EXIT();
		}
		// -UIDoorRule (to-do 20): at a hinged door - shut as you stand at it, the Buttons panel offering E, opened with E,
		// and its closer pulling it shut after you've walked away
		if (FParse::Param(FCommandLine::Get(), TEXT("UIDoorRule")))
		{
			static FVector DAt = FVector::ZeroVector;
			auto HighResShotNamed = [this](const TCHAR* N) { if (APlayerController* P = GetOwningPlayerController()) P->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), N)); };
			auto Stand = [this](const FVector& At, float Back)
			{
				APawn* Me = GetOwningPawn(); APlayerController* PC = GetOwningPlayerController(); if (!Me || !PC) return;
				if (AADPWalker* Wk = Cast<AADPWalker>(Me)) Wk->SetThirdPerson(true);
				// in front of the door on the open side: tried both ways, the side the hall is (the longer clear trace)
				FVector Best = At; float BestLen = -1.f; FVector BestDir = FVector::ForwardVector;
				for (int32 a = 0; a < 8; ++a)
				{
					const FVector Dir = FRotator(0.f, a * 45.f, 0.f).Vector(); FHitResult H;
					const FVector From = At + FVector(0, 0, 100.f), To = From + Dir * 400.f;
					const float Len = GetWorld()->LineTraceSingleByChannel(H, From, To, ECC_Visibility) ? H.Distance : 400.f;
					if (Len > BestLen) { BestLen = Len; BestDir = Dir; }
				}
				const FVector P = At + BestDir * Back + FVector(0, 0, Me->GetSimpleCollisionHalfHeight() + 5.f);
				Me->TeleportTo(P, (-BestDir).Rotation()); PC->SetControlRotation(FRotator(-5.f, (-BestDir).Rotation().Yaw, 0.f));
			};
			if (Before < 41.f && ShotClock >= 41.f)
			{
				if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 12.5f; ASunClock::Refresh();
				int32 NS = 0, NH = 0; const bool bGot = ABabylonModel::TestHingedDoor(DAt, NS, NH);
				ADP_LOG(TEXT("UIDoorRule: %d sliding doors (open by themselves), %d hinged (E / X); test door %s"), NS, NH, bGot ? *DAt.ToString() : TEXT("none"));
				if (bGot) Stand(DAt, 140.f);
			}
			if (Before < 44.f && ShotClock >= 44.f) { HighResShotNamed(TEXT("Door_1_Shut")); ADP_LOG(TEXT("UIDoorRule: by the door - Buttons panel offers it %d (open %d)"), bNearDoor ? 1 : 0, bDoorOpen ? 1 : 0); }
			if (Before < 45.f && ShotClock >= 45.f) Interact();
			if (Before < 47.f && ShotClock >= 47.f) { HighResShotNamed(TEXT("Door_2_Opened")); ADP_LOG(TEXT("UIDoorRule: after E - open %d"), bDoorOpen ? 1 : 0); }
			if (Before < 48.f && ShotClock >= 48.f) if (APawn* Me = GetOwningPawn()) Me->TeleportTo(Me->GetActorLocation() + Me->GetActorForwardVector() * -600.f, Me->GetActorRotation());
			if (Before < 55.f && ShotClock >= 55.f) { if (APawn* Me = GetOwningPawn()) Stand(DAt, 260.f); }
			if (Before < 57.f && ShotClock >= 57.f) { HighResShotNamed(TEXT("Door_3_ClosedAgain")); ADP_LOG(TEXT("UIDoorRule: after walking away - the Buttons panel says %s"), bDoorOpen ? TEXT("close (still open: WRONG)") : TEXT("open (shut again)")); }
			if (Before < 58.f && ShotClock >= 58.f) { if (FParse::Param(FCommandLine::Get(), TEXT("RevTest"))) ATerminalDoors::bRevTest = true; else ADP_SHOT_EXIT(); }   // (-RevTest: then you through both revolving doors, in and out)
		}
		// -UISticker: the no-smoking sticker on the terminal's entrance doors (to-do 31), close from both sides and from the
		// forecourt - PNG (HighResShot), midday
		if (FParse::Param(FCommandLine::Get(), TEXT("UISticker")))
		{
			static TWeakObjectPtr<ACameraActor> SCam; static FVector SAt = FVector::ZeroVector, SN = FVector::UpVector;
			if (Before < 41.f && ShotClock >= 41.f)
			{
				if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 12.5f; ASunClock::Refresh();
				for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It)
				{
					TArray<UStaticMeshComponent*> Cs; It->GetComponents(Cs);
					for (UStaticMeshComponent* C : Cs)
						if (C->GetMaterial(0) && C->GetMaterial(0)->GetName() == TEXT("M_NoSmoking")) { SAt = C->GetComponentLocation(); SN = C->GetUpVector(); break; }
					if (!SAt.IsZero()) break;
				}
				ADP_LOG(TEXT("UISticker: sticker at %s, facing %s"), *SAt.ToString(), *SN.ToString());
			}
			struct FS { const TCHAR* Name; float Dist, Side, Up; };
			const FS Shots[] = { {TEXT("Sticker_1_Front"), 120.f, 0.f, 10.f}, {TEXT("Sticker_2_Back"), -120.f, 0.f, 10.f}, {TEXT("Sticker_3_Door"), 450.f, 120.f, 20.f}, {TEXT("Sticker_4_Forecourt"), 900.f, -250.f, 30.f} };
			for (int32 i = 0; !SAt.IsZero() && i < UE_ARRAY_COUNT(Shots); ++i)
			{
				const float T0 = 43.f + i * 4.f; const FS& S = Shots[i];
				if (Before < T0 && ShotClock >= T0)
				{
					FVector Hz = SN; Hz.Z = 0; Hz = Hz.GetSafeNormal(); const FVector Rt(-Hz.Y, Hz.X, 0);
					const FVector E = SAt + Hz * S.Dist + Rt * S.Side + FVector(0, 0, S.Up);
					if (!SCam.IsValid()) SCam = GetWorld()->SpawnActor<ACameraActor>(E, (SAt - E).Rotation()); else SCam->SetActorLocationAndRotation(E, (SAt - E).Rotation());
					if (APlayerController* PC = GetOwningPlayerController()) if (SCam.IsValid()) { SCam->GetCameraComponent()->SetConstraintAspectRatio(false); SCam->GetCameraComponent()->SetFieldOfView(S.Dist > 200.f ? 55.f : 40.f); PC->SetViewTarget(SCam.Get()); }
				}
				if (Before < T0 + 3.f && ShotClock >= T0 + 3.f) if (APlayerController* PC = GetOwningPlayerController()) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 2 filename=%s"), S.Name));
			}
			if (SAt.IsZero() && Before < 43.f && ShotClock >= 43.f) ADP_ERROR(TEXT("UISticker: no sticker found on the doors"));
			if (Before < 43.f + UE_ARRAY_COUNT(Shots) * 4.f + 2.f && ShotClock >= 43.f + UE_ARRAY_COUNT(Shots) * 4.f + 2.f) ADP_SHOT_EXIT();
		}
		// -UIPanels: every door button panel in pictures (inside the fire station by each bay door, inside each hangar)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPanels")))
		{
			static TArray<TWeakObjectPtr<ABabylonModel>> Panels;
			if (Before < 41.f && ShotClock >= 41.f)
			{
				if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh();
				for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It) if (It->Model == TEXT("DoorPanel")) Panels.Add(*It);
				if (APlayerController* PCm = GetOwningPlayerController()) PCm->ConsoleCommand(TEXT("r.MotionBlurQuality 0"));
				ADP_LOG(TEXT("UIPanels: %d door panels"), Panels.Num());
			}
			for (int32 i = 0; i < Panels.Num(); ++i)
			{
				const float T0 = 43.f + i * 5.f;
				ABabylonModel* P = Panels[i].Get();
				if (!P) continue;
				// 1.4 m in front of it, a little to the side, eyes at 1.65 m
				FVector Front = P->GetActorRightVector(); const FVector Side = P->GetActorForwardVector();
				{ TArray<TTuple<UInstancedStaticMeshComponent*, int32, FString>> Bt, Pl; P->InstancesNamed(TEXT("BtnOpen"), false, Bt); P->InstancesNamed(TEXT("DoorPanelPlate"), false, Pl); FTransform Tb, Tp;
				  if (Bt.Num() && Pl.Num() && Bt[0].Get<0>()->GetInstanceTransform(Bt[0].Get<1>(), Tb, true) && Pl[0].Get<0>()->GetInstanceTransform(Pl[0].Get<1>(), Tp, true)) Front = P->GetActorRightVector() * (FVector::DotProduct(Tb.GetLocation() - Tp.GetLocation(), P->GetActorRightVector()) >= 0.f ? 1.f : -1.f); }   // (straight out of its face: the side its buttons stand out on)
				const FVector Eye = P->GetActorLocation() + Front * 45.f + FVector(0, 0, 138.f);
				if (Before < T0 && ShotClock >= T0) if (APawn* Me = GetOwningPawn()) { Me->SetActorEnableCollision(false); Me->SetActorLocationAndRotation(Eye - FVector(0, 0, 70.f), FRotator(0.f, (P->GetActorLocation() - Eye).Rotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics); if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation((P->GetActorLocation() + FVector(0, 0, 135.f) - Eye).Rotation()); }
				if (Before < T0 + 2.4f && ShotClock >= T0 + 2.4f) if (APlayerController* PC = GetOwningPlayerController()) if (PC->PlayerCameraManager)
				{
					// what's between your eye and the panel's plate (anything nearer than the plate hides it)
					const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
					TArray<FHitResult> Hs; FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPPanelSee), true); if (APawn* Me = GetOwningPawn()) Q.AddIgnoredActor(Me);
					GetWorld()->LineTraceMultiByChannel(Hs, Cam, P->GetActorLocation() + FVector(0, 0, 135.f) - Front * 30.f, ECC_Visibility, Q);
					FString L; for (const FHitResult& H : Hs) L += FString::Printf(TEXT(" [%s/%s %.1f cm]"), H.GetActor() ? *H.GetActor()->GetName() : TEXT("-"), H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("-"), H.Distance);
					ADP_LOG(TEXT("UIPanels: panel %d is %.1f cm from the eye; in the way:%s"), i, FVector::Dist(Cam, P->GetActorLocation() + FVector(0, 0, 135.f)), *L);
				}
				if (Before < T0 + 2.6f && ShotClock >= T0 + 2.6f) if (APawn* Me = GetOwningPawn()) { const FVector Far = P->GetActorLocation() + Front * 400.f + Side * 60.f + FVector(0, 0, 165.f); Me->SetActorLocationAndRotation(Far - FVector(0, 0, 70.f), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics); if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation((P->GetActorLocation() + FVector(0, 0, 120.f) - Far).Rotation()); }
				if (Before < T0 + 3.6f && ShotClock >= T0 + 3.6f) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("PanelWide_%d"), i), false, false);
				if (Before < T0 + 2.5f && ShotClock >= T0 + 2.5f) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Panel_%d"), i), false, false); ADP_LOG(TEXT("UIPanels: panel %d at %s facing %s"), i, *P->GetActorLocation().ToString(), *Front.ToString()); }
			}
			// the fire station's hall: from inside at the back, looking at the doors with their panels
			const float TH = 43.f + Panels.Num() * 5.f;
			if (Before < TH && ShotClock >= TH) { GoFireStation(2); if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(false); }
			if (Before < TH + 3.f && ShotClock >= TH + 3.f) FScreenshotRequest::RequestScreenshot(TEXT("Panel_Hall"), false, false);
			if (Before < TH + 4.f && ShotClock >= TH + 4.f) ADP_SHOT_EXIT();
		}
		// -UIPanelUse: at the fire station's panel by bay door 3: stepping up (the arm out, the finger on green), the finger
		// to red and back, green pressed (the door going up), Back (the arm down) - first person, then from behind
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPanelUse")))
		{
			auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(Name, false, false); };
			static TWeakObjectPtr<ABabylonModel> Pn;
			auto Third = [this](bool bOn) { if (AADPWalker* Wk = Cast<AADPWalker>(GetOwningPawn())) Wk->SetThirdPerson(bOn); };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep PSteps[] = {
				{40.f, [&]() { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Refresh(); Third(false);
					if (APlayerController* PCm = GetOwningPlayerController()) PCm->ConsoleCommand(TEXT("r.MotionBlurQuality 0"));
					for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It) if (It->Model == TEXT("DoorPanel") && It->Tags.Contains(FParse::Param(FCommandLine::Get(), TEXT("HangarPanel")) ? FName(TEXT("HangarDoor")) : FName(TEXT("BayDoor2")))) Pn = *It; }},
				{42.f, [&]() { if (ABabylonModel* P = Pn.Get()) if (APawn* Me = GetOwningPawn()) { const FVector F = P->GetActorRightVector(); const FVector At = P->GetActorLocation() + F * 140.f + FVector(0, 0, 95.f);
					Me->SetActorLocationAndRotation(At, FRotator(0.f, (-F).Rotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics); if (APlayerController* PCm = GetOwningPlayerController()) PCm->SetControlRotation(FRotator(-10.f, (-F).Rotation().Yaw, 0.f)); } }},
				{43.5f, [&]() { Shot(TEXT("PanelUse_Before")); ADP_LOG(TEXT("UIPanelUse: near a panel %d"), bNearPanel ? 1 : 0); }},
				{44.f, [&]() { Interact(); ADP_LOG(TEXT("UIPanelUse: E - in use %d"), ADoorPanelUse::IsActive() ? 1 : 0); }},
				{44.3f, [&]() { Shot(TEXT("PanelUse_Reaching")); }},
				{45.5f, [&]() { Shot(TEXT("PanelUse_Green")); ADoorPanelUse::TestPick(false); }},
				{46.5f, [&]() { Shot(TEXT("PanelUse_Red")); ADoorPanelUse::TestPick(true); }},
				{47.5f, [&]() { Interact(); }},
				{47.62f, [&]() { Shot(TEXT("PanelUse_Pressing")); }},
				{49.f, [&]() { Third(true); }},
				{50.f, [&]() { Shot(TEXT("PanelUse_Behind")); }},
				{51.f, [&]() { OnEscape(); ADP_LOG(TEXT("UIPanelUse: Back")); }},
				{52.f, [&]() { Shot(TEXT("PanelUse_ArmDown")); ADP_LOG(TEXT("UIPanelUse: in use %d"), ADoorPanelUse::IsActive() ? 1 : 0); if (APlayerController* PCm = GetOwningPlayerController()) { FRotator R = PCm->GetControlRotation(); R.Yaw += 150.f; R.Pitch = -5.f; PCm->SetControlRotation(R); } }},
				{60.f, [&]() { Shot(TEXT("PanelUse_Door_Opening")); }},
				{61.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : PSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UILoading: from the menus into the airport, the loading screen pictured while it works and when it's done
		if (FParse::Param(FCommandLine::Get(), TEXT("UILoading")))
		{
			if (Before < 40.f && ShotClock >= 40.f && bGame) ToggleGame();
			if (Before < 43.f && ShotClock >= 43.f) { FScreenshotRequest::RequestScreenshot(TEXT("Loading_Screen"), true, false); ADP_LOG(TEXT("LOADTEST %s %.0f%% shown %d"), *LoadStep, LoadFrac * 100.f, bLoading ? 1 : 0); }
			static bool bLogged = false;
			if (!bLogged && ShotClock > 41.f && !bLoading) { bLogged = true; ADP_LOG(TEXT("LOADTEST done after %.1f s"), LoadT); }
			if (Before < 100.f && ShotClock >= 100.f) ADP_SHOT_EXIT();
		}
		// -UIPart2: night on the apron (the terminal's brightness), the entrance canopies and doors, the tower's balcony and
		// entrance lights, then the entrance by day
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPart2")))
		{
			auto Sun = [](float H) { ASunClock::HourOverride = H; ASunClock::Theme = 1; ASunClock::Refresh(); };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep P2Steps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); Sun(22.5f); GoApron(); }},
				{56.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Part2_ApronNight"), false, false); }},
				{57.f, [&]() { GoTo(FVector(75.f, 0.f, -12.f), FVector(75.f, 3.f, 0.f)); }},
				{66.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Part2_EntranceNight"), false, false); }},
				{67.f, [this]() { GoTowerFoot(); }},
				{76.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Part2_TowerDoorNight"), false, false); }},
				{77.f, [this]() { GoTowerBalcony(); }},
				{86.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Part2_BalconyNight"), false, false); }},
				{87.f, [&]() { Sun(13.f); GoTo(FVector(75.f, 0.f, -12.f), FVector(75.f, 3.f, 0.f)); }},
				{96.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Part2_EntranceDay"), false, false); }},
				{98.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : P2Steps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIPart1: the tower cab walked forward (where you really go, "moonwalking"), the exit signs from inside the hall
		if (FParse::Param(FCommandLine::Get(), TEXT("UIPart1")))
		{
			static FVector CabStart, CabFwd;
			APawn* Me = GetOwningPawn();
			if (Me && ShotClock > 50.f && ShotClock < 54.f) Me->AddMovementInput(Me->GetActorForwardVector(), 1.f);
			struct FStep { float At; TFunction<void()> Do; };
			const FStep P1Steps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Refresh(); GoTowerCab(); }},
				{49.f, [&]() { FScreenshotRequest::RequestScreenshot(TEXT("Part1_Cab"), false, false); }},
				{50.f, [&]() { if (Me) { CabStart = Me->GetActorLocation(); CabFwd = Me->GetActorForwardVector(); } }},
				{55.f, [&]() { if (Me) { const FVector D = Me->GetActorLocation() - CabStart; ADP_LOG(TEXT("P1TEST cab walk: moved %.2f m, along the facing %.2f m, sideways %.2f m, up %.2f m"), D.Size2D() / 100.f, FVector::DotProduct(D, CabFwd) / 100.f, FVector::CrossProduct(CabFwd, D).Z / 100.f, D.Z / 100.f); } }},
				{56.f, [&]() { GoTo(FVector(75.f, 0.f, 9.f), FVector(75.f, 3.6f, 0.f)); }},
				{63.f, [&]() { FScreenshotRequest::RequestScreenshot(TEXT("Part1_ExitSign"), false, false); }},
				{64.f, [&]() { GoTo(FVector(101.f, 0.f, 7.f), FVector(101.f, 3.3f, 0.f)); }},
				{70.f, [&]() { FScreenshotRequest::RequestScreenshot(TEXT("Part1_ExitWest"), false, false); }},
				{72.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : P1Steps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIAnywhere: walk anywhere: Tórshavn, Skógafoss, Zermatt, then back to the airport
		if (FParse::Param(FCommandLine::Get(), TEXT("UIAnywhere")))
		{
			auto Look = [this](float Yaw, float Pitch) { if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(Pitch, Yaw, 0.f)); };
			struct FStep { float At; TFunction<void()> Do; };
			const FStep AnySteps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 14.f; ASunClock::Theme = 1; ASunClock::Refresh(); AWalkAnywhere::GoText(GetWorld(), TEXT("Tórshavn")); }},
				{75.f, [&]() { Look(0.f, -5.f); ADP_LOG(TEXT("ANYTEST %s"), *AWalkAnywhere::Status()); }},
				{78.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Anywhere_Torshavn"), false, false); }},
				{79.f, [&]() { AWalkAnywhere::GoText(GetWorld(), TEXT("Skógafoss")); }},
				{110.f, [&]() { Look(270.f, 5.f); ADP_LOG(TEXT("ANYTEST %s"), *AWalkAnywhere::Status()); }},
				{113.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Anywhere_Skogafoss"), false, false); }},
				{114.f, [&]() { AWalkAnywhere::GoText(GetWorld(), TEXT("46.0207, 7.7491")); }},
				{145.f, [&]() { Look(250.f, 8.f); ADP_LOG(TEXT("ANYTEST %s"), *AWalkAnywhere::Status()); }},
				{148.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Anywhere_Zermatt"), false, false); }},
				{149.f, [&]() { AWalkAnywhere::Back(GetWorld()); }},
				{158.f, [&]() { ADP_LOG(TEXT("ANYTEST %s"), *AWalkAnywhere::Status()); FScreenshotRequest::RequestScreenshot(TEXT("Anywhere_Back"), false, false); }},
				{162.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : AnySteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIGround: standing on the real ground round the airport (beyond the airfield): grass where the land cover is grassy
		if (FParse::Param(FCommandLine::Get(), TEXT("UIGround")))
		{
			static TWeakObjectPtr<ACameraActor> GCam;
			auto Stand = [this](float X, float Y, float Yaw)
			{
				APawn* P = GetOwningPawn();
				if (!P) return;
				FHitResult Hit; FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPGround), true, P);
				FVector At(X * 100.f, Y * 100.f, 0.f);
				if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 60000.f), At - FVector(0, 0, 60000.f), ECC_Visibility, Q)) At = Hit.ImpactPoint;
				P->SetActorLocation(At + FVector(0, 0, P->GetSimpleCollisionHalfHeight() + 20.f), false, nullptr, ETeleportType::TeleportPhysics);
				if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(-8.f, Yaw, 0.f));
				ADP_LOG(TEXT("GROUNDTEST at %.0f %.0f ground %.1f m hit %s"), X, Y, At.Z / 100.f, Hit.GetActor() ? *Hit.GetActor()->GetClass()->GetName() : TEXT("nothing"));
			};
			struct FStep { float At; TFunction<void()> Do; };
			const FStep GroundSteps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 14.f; ASunClock::Theme = 1; ASunClock::Refresh(); Stand(1200.f, 0.f, 0.f); }},
				{60.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Ground_1"), false, false); }},
				{61.f, [&]() { Stand(0.f, 1500.f, 90.f); }},
				{77.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Ground_2"), false, false); }},
				{78.f, [&]() { Stand(0.f, -1500.f, 270.f); }},
				{94.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("Ground_3"), false, false); }},
				{96.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : GroundSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIWorld: the world from the air: the land cover on this PC (ESA WorldCover), then the satellite pictures,
		// from 1.5 km, 8 km and 60 km above the airport, looking out over the land
		if (FParse::Param(FCommandLine::Get(), TEXT("UIWorld")))
		{
			static TWeakObjectPtr<ACameraActor> Cam;
			auto Air = [this](float Up, float Back, float LookDown)
			{
				if (!Cam.IsValid()) Cam = GetWorld()->SpawnActor<ACameraActor>();
				if (!Cam.IsValid()) return;
				Cam->SetActorLocationAndRotation(FVector(-Back * 100.f, Back * 100.f, Up * 100.f), FRotator(-LookDown, -45.f, 0.f));
				Cam->GetCameraComponent()->SetFieldOfView(70.f);
				if (APlayerController* PC = GetOwningPlayerController()) PC->SetViewTarget(Cam.Get());
			};
			struct FStep { float At; TFunction<void()> Do; };
			const FStep WorldSteps[] = {
				{44.f, [&]() { if (bGame) ToggleGame(); ASunClock::DayOverride = 172; ASunClock::HourOverride = 13.f; ASunClock::Theme = 0; ASunClock::Refresh(); for (TActorIterator<AVolumetricCloud> It(GetWorld()); It; ++It) It->SetActorHiddenInGame(true); AGlobe::UseSource(3); Air(1500.f, 3000.f, 18.f); }},
				{60.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("World_LandCover_1500m"), false, false); }},
				{61.f, [&]() { if (Cam.IsValid()) { Cam->SetActorLocationAndRotation(FVector(0.f, -600000.f, 40000.f), FRotator(-89.f, 0.f, 0.f)); } }},
				{90.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("World_LandCover_Down400m"), false, false); }},
				{91.f, [&]() { Air(8000.f, 12000.f, 25.f); }},
				{77.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("World_LandCover_8km"), false, false); }},
				{78.f, [&]() { Air(60000.f, 60000.f, 45.f); }},
				{96.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("World_LandCover_60km"), false, false); }},
				{97.f, [&]() { AGlobe::UseSource(0); Air(8000.f, 12000.f, 25.f); }},
				{115.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("World_Satellite_8km"), false, false); }},
				{116.f, [&]() { ADP_LOG(TEXT("WORLDTEST %s"), *AGlobe::Note);
					// what is big and flat out there: every actor over 5 km wide, then the ocean and the airfield hidden
					for (TActorIterator<AActor> It(GetWorld()); It; ++It) { FVector O, E; It->GetActorBounds(false, O, E); if (E.X > 250000.f || E.Y > 250000.f) ADP_LOG(TEXT("WORLDTEST big %s %s %.0f x %.0f km z %.0f..%.0f m"), *It->GetName(), *It->GetClass()->GetName(), E.X / 50000.f, E.Y / 50000.f, (O.Z - E.Z) / 100.f, (O.Z + E.Z) / 100.f); }
					for (TActorIterator<AActor> It(GetWorld()); It; ++It) if (It->GetClass()->GetName().Contains(TEXT("Ocean"))) It->SetActorHiddenInGame(true); }},
				{124.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("World_NoOcean_8km"), false, false); }},
				{125.f, [&]() { for (TActorIterator<AActor> It(GetWorld()); It; ++It) if (It->GetClass()->GetName().Contains(TEXT("Airfield")) || It->GetClass()->GetName().Contains(TEXT("Grass"))) It->SetActorHiddenInGame(true); }},
				{133.f, []() { FScreenshotRequest::RequestScreenshot(TEXT("World_NoField_8km"), false, false); }},
				{135.f, []() { ADP_SHOT_EXIT(); }},
			};
			for (const FStep& St : WorldSteps)
				if (Before < St.At && ShotClock >= St.At) St.Do();
		}
		// -UIQuit: the title screen's gear (Unreal's Settings over the menus, a picture), then its Exit (the game must quit)
		if (FParse::Param(FCommandLine::Get(), TEXT("UIQuit")) && Browser.IsValid())
		{
			if (Before < 30.f && ShotClock >= 30.f) Browser->ExecuteJavascript(TEXT("document.querySelector('.gear').click()"));
			if (Before < 36.f && ShotClock >= 36.f) FScreenshotRequest::RequestScreenshot(TEXT("TitleSettings"), true, false);
			if (Before < 33.f && ShotClock >= 33.f) Browser->ExecuteJavascript(TEXT("Promise.resolve(ue.adp.savewrite('test-1.json','hello save')).then(function(r){ue.adp.log('SAVETEST write '+r);return ue.adp.saveread('test-1.json');}).then(function(s){ue.adp.log('SAVETEST read '+s);ue.adp.savewrite('test-1.json','');}).catch(function(e){ue.adp.log('SAVETEST error '+e);});"));
			if (Before < 38.f && ShotClock >= 38.f) { if (bSettings) ToggleSettings(); Browser->ExecuteJavascript(TEXT("document.querySelector('.exit').click()")); }
		}
		// -UIUpd: the menus' Settings > Updates asks Unreal to check, and reports what came back
		if (FParse::Param(FCommandLine::Get(), TEXT("UIUpd")) && Browser.IsValid())
		{
			if (Before < 30.f && ShotClock >= 30.f) Browser->ExecuteJavascript(TEXT("var __o=window.__ueUpdate;window.__ueUpdate=function(s,c,b,v){ue.adp.log('UPDTEST got: '+s+' can='+c+' busy='+b+' ver='+v);if(__o)__o(s,c,b,v);};ue.adp.log('UPDTEST hooked='+(typeof __o));ue.adp.checkupdates();"));
		}
}

#pragma endregion

TSharedRef<SWidget> AADPHUD::WalkPlaces()
{
	// every named place as a button, then the way back
	TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6));
	for (const AWalkAnywhere::FPlace& Pl : AWalkAnywhere::Places())
	{
		const double La = Pl.Lat, Lo = Pl.Lon; const FString N = Pl.Name;
		Box->AddSlot()[Button(N.ToUpper(), [this, La, Lo, N]() { AWalkAnywhere::Go(GetWorld(), Lo, La, N); if (bSettings) ToggleSettings(); })];
	}
	Box->AddSlot()[Button(TEXT("BACK TO THE AIRPORT"), [this]() { AWalkAnywhere::Back(GetWorld()); if (bSettings) ToggleSettings(); })];
	return Box;
}

// The Settings panel (owner, 2026-11-16): the creator's neon look; the categories down the left, the chosen one's
// options in the bigger panel beside it (only that category's); Perf log second to last, About last.
TSharedRef<SWidget> AADPHUD::MakeSettingsFrame(TSharedRef<SVerticalBox> CatGraphics, TSharedRef<SVerticalBox> CatSound, TSharedRef<SVerticalBox> CatWorld, TSharedRef<SVerticalBox> CatControls, TSharedRef<SVerticalBox> CatUpdates)
{
	static const TCHAR* Names[] = {TEXT("Graphics"), TEXT("Sound"), TEXT("World"), TEXT("Realism"), TEXT("Controls"), TEXT("Updates"), TEXT("Perf log"), TEXT("About")};
	static const TCHAR* Notes[] = {TEXT("Quality, light, glow and blur, grass, field of view, frame limit"), TEXT("The loudspeakers, each kind of call on its own"),
		TEXT("Satellite pictures, time of year, weather and puddles, the world's terrain, walk anywhere"), TEXT("How long the work takes: maintenance in the hangar"), TEXT("Keyboard and gamepad"),
		TEXT("Your version and new ones"), TEXT("How smoothly the game runs: the stress walk and its reports"), TEXT("The game, its version and its makers")};
	GNeonUI = true;
	// Realism (owner, 2026-11-26, to-do 311): how long an aircraft's maintenance takes in game time - each check takes its
	// length from this when it begins (a running one keeps its own); kept in GameUserSettings (ADP.Realism MaintTime)
	GNeonLastHead.Reset(); GNeonNoDividers = false;
	TSharedRef<SHorizontalBox> MaintRow = SNew(SHorizontalBox);
	{
		const TCHAR* MtNames[] = {TEXT("QUICK  -  30 MIN"), TEXT("FAST  -  1.5 TO 3 H BY FAULT"), TEXT("REAL")};
		for (int32 m = 0; m < 3; ++m)
			MaintRow->AddSlot().AutoWidth().Padding(0, 0, 4, 0)[ChoiceButton(MtNames[m], [m]() { ADPMaint::SetMaintTime(m); }, [m]() { return ADPMaint::MaintTime() == m; })];
	}
	TSharedRef<SVerticalBox> CatRealism = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Caption(TEXT("Maintenance time (in game time, so it follows the game's speed)"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 6)[MaintRow]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
		[
			SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([]()
			{
				FString T = TEXT("Each check takes its length from this when it begins; one already under way keeps its own.\n");
				const int32 Md = ADPMaint::MaintTime();
				for (const ADPMaint::FFault& Fl : ADPMaint::Faults())
				{
					const FString Real = Fl.RealH > 0.0 ? FString::Printf(TEXT("%.0f h"), Fl.RealH) : FString(TEXT("the check's real length (about 10 h, 14 days, 42 days for an A320)"));
					T += FString::Printf(TEXT("\n%s:  %s"), Fl.Name, Md == 0 ? TEXT("30 min") : Md == 1 ? *FString::Printf(TEXT("%g h"), Fl.FastH) : *Real);
				}
				return FText::FromString(T);
			})
		];
	// Perf log: the stress walk, its last report (copy it to share), and the logs' folder
	GNeonLastHead.Reset(); GNeonNoDividers = false;
	TSharedRef<SVerticalBox> CatPerf = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[Caption(TEXT("The stress walk: the game walks the airport by itself and measures it (outside, the Grand Hall, the stairs, the escalator, Floor 2, a gate and its jetway, the apron), then shows what it found. Every very slow frame, with its cause and place, also goes to ADP-Perf.log."))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6))
			+ SWrapBox::Slot()[Button(TEXT("Start the stress walk"), [this]() { if (bSettings) ToggleSettings(); StartStressWalk(); })]
			+ SWrapBox::Slot()[Button(TEXT("Copy the last report"), []() { FString R; FFileHelper::LoadFileToString(R, *(FPaths::ProjectLogDir() / TEXT("StressWalk-Report.txt"))); FPlatformApplicationMisc::ClipboardCopy(*R); })]
			+ SWrapBox::Slot()[Button(TEXT("Open the logs' folder"), []() { FPlatformProcess::ExploreFolder(*(FPaths::ProjectLogDir() / TEXT("ADP-Perf.log"))); })]
			+ SWrapBox::Slot()[Button(TEXT("Problem log"), []() { FPlatformProcess::ExploreFolder(*(FPaths::ProjectLogDir() / TEXT("Problems.log"))); })]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Caption(TEXT("The last stress walk's report"))]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.35f)).Padding(10)
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Mono", 9)).ColorAndOpacity(FLinearColor(0.8f, 0.92f, 1.f)).AutoWrapText(true)
				.Text_Lambda([]()
				{
					static double At = -100.0; static FString R;
					if (FPlatformTime::Seconds() - At > 2.0)
					{
						At = FPlatformTime::Seconds(); R.Reset();
						if (!FFileHelper::LoadFileToString(R, *(FPaths::ProjectLogDir() / TEXT("StressWalk-Report.txt")))) R = TEXT("No stress walk yet: press Start the stress walk (or Stress walk on the title screen).");
					}
					return FText::FromString(R);
				})
			]
		];
	GNeonLastHead.Reset();
	TSharedRef<SVerticalBox> CatAbout = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[SNew(STextBlock).Text(FText::FromString(TEXT("AIRPORT DYNASTY PRO"))).Font(Neon::Face(20, 120)).ColorAndOpacity(Neon::Paper)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)[SNew(STextBlock).Font(Neon::Face(10, 40)).ColorAndOpacity(Neon::Cyan).Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("PC edition %s  -  Unreal Engine %s"), *UpdaterVersion(), *FEngineVersion::Current().ToString(EVersionComponent::Patch))); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Caption(TEXT("Made by Pixel Norma."))]
		+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(9, "Regular")).ColorAndOpacity(Ink).AutoWrapText(true).Text(FText::FromString(TEXT("The world's terrain: Copernicus DEM GLO-90 (DLR e.V. 2010-2014 and Airbus Defence and Space GmbH 2014-2018, provided under COPERNICUS by the European Union and ESA), the Faroese Environment Agency (Umhvorvisstovan, DSM haeddarmodell 2015) and the National Land Survey of Iceland. Satellite pictures: EOX Sentinel-2 cloudless, NASA Landsat and Blue Marble. Globe: Cesium for Unreal.")))];
	GNeonUI = false;
	static const FSlateRoundedBoxBrush Plate(FLinearColor(0.05f, 0.035f, 0.14f, 0.55f), 8.f, FLinearColor(Neon::Cyan.R, Neon::Cyan.G, Neon::Cyan.B, 0.14f), 1.f);   // (the options' own glass plate)
	TSharedRef<SWidget> Panels[] = {CatGraphics, CatSound, CatWorld, CatRealism, CatControls, CatUpdates, CatPerf, CatAbout};
	TSharedRef<SWidgetSwitcher> Switch = SNew(SWidgetSwitcher).WidgetIndex_Lambda([this]() { return SettingsCat; });
	for (TSharedRef<SWidget>& P : Panels) Switch->AddSlot()[SNew(SScrollBox) + SScrollBox::Slot().Padding(FMargin(4, 2, 16, 10))[P]];
	// the categories: a bar each as on the title screen, pink and lit for the one open, brighter under the mouse
	TSharedRef<SVerticalBox> Tabs = SNew(SVerticalBox);
	for (int32 i = 0; i < UE_ARRAY_COUNT(Names); ++i)
	{
		TSharedPtr<SButton> B;
		TSharedRef<SButton> Btn = SAssignNew(B, SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0)
			.OnClicked_Lambda([this, i]() { SettingsCat = i; return FReply::Handled(); });
		TWeakPtr<SButton> W = B;
		Btn->SetContent(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(3)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor_Lambda([this, i]() { return SettingsCat == i ? Neon::Pink : FLinearColor(Neon::Cyan.R, Neon::Cyan.G, Neon::Cyan.B, 0.7f); })]]
			+ SHorizontalBox::Slot().FillWidth(1)
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(FMargin(16, 10))
				.BorderBackgroundColor_Lambda([this, i, W]() { const bool bHover = W.IsValid() && W.Pin()->IsHovered(); return SettingsCat == i ? Neon::BarLit : bHover ? FLinearColor(0.16f, 0.07f, 0.32f, 0.85f) : Neon::BarFill; })
				[SNew(STextBlock).Text(FText::FromString(FString(Names[i]).ToUpper())).Font(Neon::Face(12, 110)).ColorAndOpacity_Lambda([this, i]() { return SettingsCat == i ? FSlateColor(FLinearColor::White) : FSlateColor(Neon::Paper); })]
			]);
		Tabs->AddSlot().AutoHeight().Padding(0, 0, 0, 6)[Btn];
	}
	return Neon::Panel(
		SNew(SBox).WidthOverride(1060).HeightOverride(660)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(240)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Neon::Small(TEXT("Airport Dynasty Pro"))]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 18)[SNew(STextBlock).Text(FText::FromString(TEXT("SETTINGS"))).Font(Neon::Face(24, 160)).ColorAndOpacity(Neon::Pink)]
					+ SVerticalBox::Slot().AutoHeight()[Tabs]
					+ SVerticalBox::Slot().FillHeight(1)[SNullWidget::NullWidget]
					+ SVerticalBox::Slot().AutoHeight()[Neon::Bar(TEXT("Close  (Tab)"), [this]() { ToggleSettings(); })]
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(18, 0)[SNew(SBox).WidthOverride(1)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Neon::Edge)]]
			+ SHorizontalBox::Slot().FillWidth(1)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Neon::Face(18, 140)).ColorAndOpacity(Neon::Paper).Text_Lambda([this]() { return FText::FromString(FString(Names[FMath::Clamp(SettingsCat, 0, 7)]).ToUpper()); })]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 14)[SNew(STextBlock).Font(Neon::Face(9, 60)).ColorAndOpacity(FLinearColor(Neon::Cyan.R, Neon::Cyan.G, Neon::Cyan.B, 0.75f)).Text_Lambda([this]() { return FText::FromString(Notes[FMath::Clamp(SettingsCat, 0, 7)]); })]
				+ SVerticalBox::Slot().FillHeight(1)
				[
					SNew(SBorder).BorderImage(&Plate)
					.Padding(FMargin(16, 14, 6, 10))
					[Switch]
				]
			]
		], 22.f);
}

void AADPHUD::OpenJetMenu(int32 J)
{
	bJetMenu = true; JetMenuJ = J; AJetwayRigs::LastNote.Reset();
	UpdateMouse();
	ADP_LOG(TEXT("Jetway control panel: open (%d)"), J);
}

void AADPHUD::CloseJetMenu()
{
	bJetMenu = false; JetMenuJ = -1;
	UpdateMouse();
}

int32 AADPHUD::NearJetway(float MaxCm) const
{
	// the jetway whose cab is nearest you, within reach (the lower-right button's)
	const APawn* Me = GetOwningPawn(); AJetwayRigs* JR = Me ? AJetwayRigs::Get(GetWorld()) : nullptr;
	return JR ? JR->Nearest(Me->GetActorLocation(), MaxCm) : INDEX_NONE;
}

STalkCard* AADPHUD::TalkNow() const
{
	const AADPPeople* Pp = TalkCard.IsValid() ? AADPPeople::Get(GetWorld()) : nullptr;
	return Pp && Pp->MenuOpen() && !bGame && !HoldingDevice() && !bDevice && !bSettings && !bWardrobe && !bWhoAreYou && PhoneDir == 0 ? TalkCard.Get() : nullptr;
}

// -UIStrollers (owner, 2026-11-19): the passengers about the Grand Hall and Floor 2 - started, then pictures (its own
// function: AADPHUD::Tick had grown too big for the compiler to optimise)
void AADPHUD::TestStrollers(float Before, float ShotClock)
{
			APlayerController* PC = GetOwningPlayerController();
			if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Refresh(); if (AADPPeople* Pp = AADPPeople::Get(GetWorld())) Pp->StartWanderers(); }
			static TWeakObjectPtr<ACameraActor> SCam;
			auto View = [&](const FVector& EyeP, const FVector& AtP)
			{
				// (from your own eyes: you stand there and look - a spawned camera came out black here)
				const FVector Eye = FTerminalPlan::ToWorld(EyeP.X, EyeP.Y, EyeP.Z), At = FTerminalPlan::ToWorld(AtP.X, AtP.Y, AtP.Z);
				if (APawn* MeP = PC ? PC->GetPawn() : nullptr) { MeP->TeleportTo(Eye - FVector(0, 0, 70.f), FRotator(0.f, (At - Eye).Rotation().Yaw, 0.f)); PC->SetControlRotation((At - Eye).Rotation()); PC->SetViewTarget(MeP); }
			};
			struct FV { float At; FVector Eye, Look; const TCHAR* Name; };
			const FV Views[] = {
				{ 70.f, FVector(40.f, 4.5f, 2.f), FVector(80.f, 0.5f, 18.f), TEXT("Strollers-1-hall") },
				{ 95.f, FVector(110.f, 4.5f, 28.f), FVector(70.f, 0.5f, 10.f), TEXT("Strollers-2-hall-back") },
				{ 120.f, FVector(18.f, 8.0f, 32.f), FVector(70.f, 6.5f, 45.f), TEXT("Strollers-3-floor2") },
				{ 145.f, FVector(30.f, 8.2f, 60.f), FVector(110.f, 6.5f, 60.f), TEXT("Strollers-4-corridor") },
				{ 170.f, FVector(-100.f, 8.2f, 50.f), FVector(-140.f, 6.5f, 30.f), TEXT("Strollers-5-taxfree") } };
			for (const FV& V : Views)
			{
				if (Before < V.At - 4.f && ShotClock >= V.At - 4.f) View(V.Eye, V.Look);
				if (Before < V.At && ShotClock >= V.At && PC) { PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1920x1080 filename=%s"), V.Name), true); ADP_LOG(TEXT("UIStrollers: picture %s"), V.Name); }
			}
			// a close look at one sitting and one leaning, wherever they are (2.6 m in front of them, at eye height)
			for (int32 K = 0; K < 3; ++K)
			{
				const float T0 = 176.f + K * 6.f;
				if (Before < T0 && ShotClock >= T0 && PC)
					if (AADPPeople* Pp = AADPPeople::Get(GetWorld()))
					{
						FVector At, Fc;
						if (Pp->StrollerDoing(K, At, Fc)) { FVector Eye = At + (K == 0 ? (FVector::CrossProduct(FVector::UpVector, Fc.GetSafeNormal2D()) * 200.f + Fc.GetSafeNormal2D() * 90.f) : Fc.GetSafeNormal2D() * 260.f) + FVector(0, 0, K == 0 ? 75.f : K == 1 ? 90.f : 60.f); /* (the sitting one from the side: the thighs on the cushion) */ { FHitResult Hc; FCollisionQueryParams Qc(SCENE_QUERY_STAT(StrollCam), false); const FVector A0 = At + FVector(0, 0, Eye.Z - At.Z); if (GetWorld()->LineTraceSingleByChannel(Hc, A0, Eye, ECC_Visibility, Qc)) Eye = Hc.ImpactPoint - (Eye - A0).GetSafeNormal() * 30.f; } if (AADPWalker* Wk = Cast<AADPWalker>(PC->GetPawn())) if (AActor* H = Wk->HumanActor()) H->SetActorHiddenInGame(true); if (APawn* MeP = PC->GetPawn()) { MeP->SetActorEnableCollision(false); if (ACharacter* Ch = Cast<ACharacter>(MeP)) Ch->GetCharacterMovement()->DisableMovement(); MeP->SetActorLocation(Eye - FVector(0, 0, 70.f), false, nullptr, ETeleportType::TeleportPhysics); PC->SetControlRotation((At + FVector(0, 0, 60.f) - Eye).Rotation()); } ADP_LOG(TEXT("UIStrollers: looking at one %s"), K == 0 ? TEXT("sitting") : K == 1 ? TEXT("leaning") : TEXT("standing or walking")); }
						else ADP_LOG(TEXT("UIStrollers: none %s right now"), K == 0 ? TEXT("sitting") : TEXT("leaning"));
					}
				if (Before < T0 + 3.f && ShotClock >= T0 + 3.f && PC) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1920x1080 filename=Strollers-%d-%s"), 6 + K, K == 0 ? TEXT("sitting") : K == 1 ? TEXT("leaning") : TEXT("feet")), true);
			}
			if (Before < 194.f && ShotClock >= 194.f) ADP_SHOT_EXIT();
		}

// -UICoaches (owner, 2026-11-19): the seven coaches in their stands on the forecourt - one picture with all of them from
// above the road, one along the row at eye height
// -UIChablais (with -Site=chablais -LocalTerrain): the new site looked at (2026-11-20): from both runway ends along it
// (the lake and Villeneuve one way, the Dents du Midi the other), from the apron across to the mountains, and back at
// the terminal from beyond the runway; a summer afternoon
void AADPHUD::TestChablais(float Before, float ShotClock)
{
			// (the tour starts 40 s in or once the world has finished loading, whichever is later: a busy PC loads slower)
			static float Off = -1.f; if (Off < 0.f && ShotClock >= 40.f && ADPLateWorld::Done()) Off = ShotClock - 40.f;
			const float B2 = Off < 0.f ? 0.f : Before - Off, C2 = Off < 0.f ? 0.f : ShotClock - Off;
			// (-UIChablaisRoads / -UIChablaisShow: only their own list of spots, straight after the start)
			const bool bList = FParse::Param(FCommandLine::Get(), TEXT("UIChablaisRoads")) || FParse::Param(FCommandLine::Get(), TEXT("UIChablaisShow")) || FParse::Param(FCommandLine::Get(), TEXT("UIChablaisNew")) || FParse::Param(FCommandLine::Get(), TEXT("UIChablaisTraffic")) || FParse::Param(FCommandLine::Get(), TEXT("UITugShot"));
			auto Shot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(Name, false, false); };   // (the window's own size: run it at 3840 x 2160)
			const FAirfieldData& F = AAirfield::Shared();
			auto Go = [&](float X, float Y, float LX, float LY, float LH) { GoTo(FVector(X, 0.f, Y), FVector(LX, LH, LY)); };
			if (B2 < 40.f && C2 >= 40.f) { if (bGame) ToggleGame(); if (GameBox.IsValid()) GameBox->SetVisibility(EVisibility::Collapsed); bMiniAway = true;   // (the menu page away: the 3D world on screen, owner 2026-11-20)
			 ASunClock::DayOverride = 200; ASunClock::HourOverride = FParse::Param(FCommandLine::Get(), TEXT("UIChablaisShow")) ? 11.f : 15.f; ASunClock::Theme = 1; ASunClock::Refresh();
			 for (TActorIterator<ASiteTrees> It(GetWorld()); It; ++It) It->RefreshSeason();   // (the trees' season with the tour's summer day at once)
			 Go(F.RwyX0 + 200.f, F.RwyY - 70.f, F.RwyX0 + 2400.f, F.RwyY, 40.f); }
			// (30 s at each spot: the terrain's finer tiles load in first)
			if (!bList && B2 < 70.f && C2 >= 70.f) Shot(TEXT("Chablais_1_Runway_North"));
			if (!bList && B2 < 71.f && C2 >= 71.f) Go(F.RwyX1 - 200.f, F.RwyY - 70.f, F.RwyX1 - 2400.f, F.RwyY, 120.f);
			if (!bList && B2 < 100.f && C2 >= 100.f) Shot(TEXT("Chablais_2_Runway_South"));
			if (!bList && B2 < 101.f && C2 >= 101.f) Go(81.f, F.AY + 31.5f, 81.f, F.AY + 1500.f, 120.f);
			if (!bList && B2 < 130.f && C2 >= 130.f) Shot(TEXT("Chablais_3_Apron_West"));
			if (!bList && B2 < 131.f && C2 >= 131.f) Go(81.f, F.BY + 60.f, 81.f, -300.f, 60.f);
			if (!bList && B2 < 160.f && C2 >= 160.f) Shot(TEXT("Chablais_4_Terminal_East"));
			// the whole airport from the drone, 50 m up, gently down so the mountains round it are in too (owner, 2026-11-20)
			auto Fly = [this](float X, float Y, float H, float LX, float LY, float Pitch)
			{
				if (!Drone.IsValid()) EnterDrone();
				if (ADroneCam* D = Drone.Get())
				{
					D->SetTestInput(0.f, 0.f, 0.f, false);
					const FVector At = FTerminalPlan::ToWorld(X, H, Y), To = FTerminalPlan::ToWorld(LX, 0.f, LY);
					D->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
					if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FRotator(Pitch, (To - At).Rotation().Yaw, 0.f));
				}
				HideUI();
			};
			if (!bList && B2 < 161.f && C2 >= 161.f) Fly(F.RwyX0 - 700.f, -500.f, 50.f, 300.f, 900.f, -9.f);
			if (!bList && B2 < 190.f && C2 >= 190.f) Shot(TEXT("Chablais_5_Drone_Corner"));
			if (!bList && B2 < 191.f && C2 >= 191.f) Fly(81.f, 1750.f, 50.f, 81.f, -300.f, -8.f);   // (from the west, over the Rhone side: east of the terminal the mountainside rises at once)
			if (!bList && B2 < 220.f && C2 >= 220.f) Shot(TEXT("Chablais_6_Drone_West"));
			if (!bList && B2 < 221.f && C2 >= 221.f) Fly(F.RwyX1 + 900.f, F.RwyY, 50.f, F.RwyX1 + 5000.f, F.RwyY, -6.f);   // (north of the runway: the shore and the lake)
			if (!bList && B2 < 250.f && C2 >= 250.f) Shot(TEXT("Chablais_7_Drone_Lake"));
			// every spawn spot, as in the Iceland edition (they are the terminal's own, so the same here): 20 s each to load
			struct FSpot { const TCHAR* Name; TFunction<void()> Go; };
			TArray<FSpot> Spots = {
				{TEXT("Chablais_08_Entrance"), [this]() { GoEntrance(); }}, {TEXT("Chablais_09_BaggageClaim"), [this]() { GoClaim(); }},
				{TEXT("Chablais_10_Gate4_Upper"), [this]() { GoGate4(); }}, {TEXT("Chablais_11_Apron_Jetway"), [this]() { GoApron(); }},
				{TEXT("Chablais_12_Gate13"), [this]() { GoGate13(); }}, {TEXT("Chablais_13_TaxFree"), [this]() { GoTaxFree(); }},
				{TEXT("Chablais_14_FireStation"), [this]() { GoFireStation(0); }}, {TEXT("Chablais_15_Hangar"), [this]() { GoHangar(0, 0); }},
				{TEXT("Chablais_16_TowerCab"), [this]() { GoTowerCab(); }}, {TEXT("Chablais_17_TowerFoot"), [this]() { GoTowerFoot(); }}};
			// -UIChablaisRoads: the roads instead (forecourt and coaches, the road behind the terminal, the way to the town, and
			// the main entrance in the morning light)
			if (FParse::Param(FCommandLine::Get(), TEXT("UIChablaisRoads")))
				Spots = {
					{TEXT("ChablaisRoads_1_Forecourt"), [this, Fly]() { Fly(200.f, -420.f, 40.f, 200.f, 0.f, -16.f); }},
					{TEXT("ChablaisRoads_2_BehindTerminal"), [this]() { if (Drone.IsValid()) LeaveDrone(); GoTo(FVector(72.f, 0.f, -255.f), FVector(600.f, 1.7f, -255.f)); }},
					{TEXT("ChablaisRoads_3_ToTown"), [this, Fly]() { Fly(1000.f, -420.f, 35.f, 2197.f, -1166.f, -7.f); }},
					{TEXT("ChablaisRoads_4_LinkStart"), [this]() { if (Drone.IsValid()) LeaveDrone(); GoTo(FVector(2150.f, 0.f, -1155.f), FVector(2600.f, 1.7f, -1300.f)); }},
					{TEXT("ChablaisRoads_5_EntranceMorning"), [this]() { ASunClock::HourOverride = 9.f; ASunClock::Refresh(); GoEntrance(); }}};
			// -UIChablaisShow: the owner's showcase (2026-11-20): the 10-20 cm Swiss photo on the ground and the mountains from
			// several heights, the terminal all round and close, a jetway three ways, gate 4 out to the mountains, the fire
			// station three ways, the hangars (one with the mountains), the tower, a taxiway, and the whole runway from above its
			// end and from behind its corner; a summer day at 11:00
			if (FParse::Param(FCommandLine::Get(), TEXT("UIChablaisShow")))
			{
				const float RX0 = F.RwyX0, RX1 = F.RwyX1, RY = F.RwyY, AY = F.AY;
				Spots = {
					{TEXT("Show_01_High_North_Lake"), [=, this]() { Fly(RX0 - 1500.f, RY, 300.f, RX1, RY, -12.f); }},
					{TEXT("Show_02_High_South_DentsDuMidi"), [=, this]() { Fly(RX1 + 1500.f, RY, 300.f, RX0, RY, -10.f); }},
					{TEXT("Show_03_Ground_Photo_Fields"), [=, this]() { Fly(81.f, 2300.f, 80.f, 81.f, 2380.f, -50.f); }},
					{TEXT("Show_04_Lake_Shore"), [=, this]() { Fly(RX1 + 1200.f, RY + 600.f, 120.f, RX1 + 3000.f, RY + 600.f, -18.f); }},
					{TEXT("Show_05_Mountains_East"), [=, this]() { Fly(81.f, 2500.f, 200.f, 81.f, -3000.f, 1.f); }},
					{TEXT("Show_06_Terminal_Front"), [=, this]() { Fly(150.f, -650.f, 70.f, 150.f, 0.f, -8.f); }},
					{TEXT("Show_07_Terminal_Back"), [=, this]() { Fly(90.f, 430.f, 40.f, 90.f, 40.f, -7.f); }},   // (to-do 169: closer - the airside face fills the frame)
					{TEXT("Show_08_Terminal_Side_South"), [=, this]() { Fly(-290.f, -60.f, 30.f, 120.f, 60.f, -5.f); }},   // (169: from the south-west corner, close)
					{TEXT("Show_09_Terminal_Side_North"), [=, this]() { Fly(480.f, -60.f, 30.f, 60.f, 60.f, -5.f); }},   // (169: from the north-east corner, close)
					{TEXT("Show_10_Terminal_Close_From_Crossing"), [=, this]() { Fly(100.f, -45.f, 14.f, 100.f, 5.f, -22.f); }},
					{TEXT("Show_11_Jetway_Apron"), [this]() { GoApron(); }},
					{TEXT("Show_12_Jetway_Side_Low"), [=, this]() { Fly(150.f, 140.f, 4.f, 186.f, 100.f, -5.f); }},
					{TEXT("Show_13_Jetway_Above"), [=, this]() { Fly(215.f, 150.f, 16.f, 186.f, 95.f, -16.f); }},   // (169: lower, the bridge and its cab in line)
					{TEXT("Show_14_Gate4_Mountains"), [this]() { GoGate4(); }},
					{TEXT("Show_15_FireStation_Front"), [=, this]() { Fly(-1090.f, -70.f, 28.f, -1180.f, 23.f, -12.f); }},   // (169: the sunny three-quarter view, no walker in front)
					{TEXT("Show_16_FireStation_Hero"), [this]() { GoFireStation(1); }},
					{TEXT("Show_17_FireStation_Bays"), [this]() { GoFireStation(2); }},
					{TEXT("Show_18_Hangar"), [this]() { GoHangar(0, 0); }},
					{TEXT("Show_19_Hangars_Mountains"), [=, this]() { Fly(-350.f, 1050.f, 25.f, -350.f, 1700.f, -4.f); }},
					{TEXT("Show_20_Tower_Cab"), [=, this]() { Fly(ATowerADC::AtX + 70.f, ATowerADC::AtZ - 40.f, ATowerADC::CabY + 4.f, ATowerADC::AtX, ATowerADC::AtZ, 4.f); }},   // (169: the cab from outside at its height, the glass and the controllers' desks)
					{TEXT("Show_21_Tower_Balcony"), [=, this]() { Fly(ATowerADC::AtX + 9.f, ATowerADC::AtZ + 9.f, ATowerADC::CabY + 2.5f, ATowerADC::AtX + 400.f, ATowerADC::AtZ + 160.f, -7.f); }},   // (169: just outside the balcony rail, out over the apron - no glass or chair in the way)
					{TEXT("Show_22_Taxiway"), [this, RX0, AY]() { GoTo(FVector(900.f, 0.f, AY), FVector(RX0, 3.f, AY + 120.f)); }},
					{TEXT("Show_23_Runway_From_End_High"), [=, this]() { Fly(RX0 - 150.f, RY, 80.f, RX1, RY, -3.f); }},
					{TEXT("Show_24_Runway_From_Corner"), [=, this]() { Fly(RX0 - 700.f, RY - 700.f, 120.f, RX1, RY + 200.f, -5.f); }}};
			}
			// -UIChablaisNew (2026-11-21 night): the real trees (summer, autumn, winter), the Swiss flags, the bilingual welcome
			// and boards, the holographic map's mountain names
			if (FParse::Param(FCommandLine::Get(), TEXT("UIChablaisNew")))
			{
				const float RX1 = F.RwyX1, RY = F.RwyY;
				auto Season = [this](int32 Day) { ASunClock::DayOverride = Day; ASunClock::Refresh(); for (TActorIterator<ASiteTrees> It(GetWorld()); It; ++It) It->RefreshSeason(); };
				Spots = {
					{TEXT("New_01_Trees_Slope_East"), [=, this]() { Season(200); Fly(81.f, -700.f, 140.f, 81.f, -2600.f, -9.f); }},
					{TEXT("New_02_Trees_Plain_Low"), [=, this]() { Fly(700.f, 1500.f, 18.f, 1100.f, 1900.f, -4.f); }},
					{TEXT("New_03_Trees_Lake_Shore"), [=, this]() { Fly(RX1 + 600.f, RY + 300.f, 70.f, RX1 + 2500.f, RY + 900.f, -6.f); }},
					{TEXT("New_04_Trees_Autumn"), [=, this]() { Season(290); Fly(81.f, -700.f, 140.f, 81.f, -2600.f, -9.f); }},
					{TEXT("New_05_Trees_Winter"), [=, this]() { Season(20); Fly(81.f, -700.f, 140.f, 81.f, -2600.f, -9.f); }},
					{TEXT("New_06_Flag_FireStation"), [=, this]() { Season(200); Fly(-1168.f, -44.f, 7.f, -1180.f, -26.f, 8.f); }},
					{TEXT("New_07_Flag_Forecourt"), [=, this]() { Fly(40.f, -80.f, 4.f, 60.f, -56.f, 16.f); }},
					{TEXT("New_08_Welcome_Sign"), [=, this]() { Fly(75.f, -45.f, 8.f, 75.f, 0.f, 3.f); }},
					{TEXT("New_09_Board_Bilingual"), [this]() { if (Drone.IsValid()) LeaveDrone(); GoTo(FVector(70.f, 0.f, 20.f), FVector(70.f, 4.2f, 29.75f)); }},
					{TEXT("New_10_Holomap_Mountains"), [this]() { if (Drone.IsValid()) LeaveDrone(); GoEntrance(); }}};
			}
			// -UIChablaisTraffic (with -SimTrafficShot): the simulation's aircraft pushing back, taxiing and taking off (to-do 191)
			if (FParse::Param(FCommandLine::Get(), TEXT("UIChablaisTraffic")))
			{
				// (the camera finds the simulation's moving aircraft - or its parked ones - and looks at it from 70 m off, 35 m up)
				auto Watch = [this, Fly, &F]()
				{
					AActor* Target = nullptr;
					for (TActorIterator<AActor> It(GetWorld()); It && !Target; ++It) for (const FName& Tg : It->Tags) if (Tg.ToString().StartsWith(TEXT("MOVE/"))) { Target = *It; break; }
					for (TActorIterator<AActor> It(GetWorld()); It && !Target; ++It) for (const FName& Tg : It->Tags) if (Tg.ToString().StartsWith(TEXT("SIM/"))) { Target = *It; break; }
					if (!Target) { Fly(150.f, F.TY + 120.f, 45.f, 150.f, 60.f, -30.f); return; }
					const FVector W = Target->GetActorLocation(); const float PX = W.X / 100.f, PY = -W.Y / 100.f;
					Fly(PX + 50.f, PY + 50.f, 35.f, PX, PY, -24.f);
				};
				Spots.Reset();
				static const TCHAR* Names[] = {TEXT("Traffic_01"), TEXT("Traffic_02"), TEXT("Traffic_03"), TEXT("Traffic_04"), TEXT("Traffic_05"), TEXT("Traffic_06"), TEXT("Traffic_07"), TEXT("Traffic_08"),
					TEXT("Traffic_09"), TEXT("Traffic_10"), TEXT("Traffic_11"), TEXT("Traffic_12"), TEXT("Traffic_13"), TEXT("Traffic_14"), TEXT("Traffic_15"), TEXT("Traffic_16"), TEXT("Traffic_17"), TEXT("Traffic_18")};
				for (const TCHAR* N : Names) Spots.Add({N, Watch});
			}
			// -UITugShot (with -SimTrafficShot): the tugs at work (Tugs.h) - out of the park, waiting beside the stand, in to the
			// nose, the pushback, backing off and home; the camera 18 m off the tug, 9 m up
			if (FParse::Param(FCommandLine::Get(), TEXT("UITugShot")))
			{
				auto WatchTug = [this, Fly]()
				{
					// (-ShotHour=H: the site's hour for the pictures - day 13, night 22: the lamps and beacons in the dark)
					float H = -1.f; if (FParse::Value(FCommandLine::Get(), TEXT("ShotHour="), H) && ASunClock::HourOverride != H) { ASunClock::HourOverride = H; ASunClock::Refresh(); }
					FVector At; float Yaw = 0.f; bool bHooked = false; ATugs* Tg = ATugs::Get(GetWorld());
					{ TArray<FVector> Pp; FVector Sd; if (Tg && Tg->WatchPoints(Pp, Sd)) return; }   // (work going on: the tracking camera has it)
					bool bAtGate = false; if (!Tg || !Tg->WatchSpot(At, Yaw, &bHooked, &bAtGate)) return;
					const float PX = At.X / 100.f, PY = -At.Y / 100.f;
					// hooked on: straight down from 45 m over the towbar - the tug, the bar and the aircraft's nose in one picture
					// (at the aircraft: low from its left front - the handler at the towbar head and the nose gear, the tug, the nose -
					//  a top-down view hid the crew under the nose)
					if (bHooked)
					{
						const FVector Fw = FRotator(0.f, Yaw, 0.f).Vector();                 // (the tug faces the aircraft)
						const FVector Head = At + Fw * 790.f, AcF = -Fw, AcL = FVector(AcF.Y, -AcF.X, 0.f) * (bAtGate ? -1.f : 1.f);   // (at the gate from its right: its left is the jetway, the terminal)   // (owner 2026-11-21: he likes this angle for the pushback - from the aircraft's left)
						const FVector Cam = Head + AcL * 1300.f + AcF * 900.f;
						Fly(Cam.X / 100.f, -Cam.Y / 100.f, 4.5f, Head.X / 100.f, -Head.Y / 100.f, -14.f); return;
					}   // (centred between the tug and the tow fitting: the whole tug, its bar and the aircraft's nose in view)
					const FVector Side = FRotator(0.f, Yaw + 60.f, 0.f).Vector();
					Fly(PX + Side.X * 14.f, PY - Side.Y * 14.f, 6.f, PX, PY, -20.f);   // (14 m off, 6 m up: the crew big enough to see)
				};
				Spots.Reset();
				// (24 pictures: the crew's whole cycle - in, coupling by hand, the push, the pin shown, home - takes longer)
				static const TCHAR* TugNames[] = {TEXT("Tug_01"), TEXT("Tug_02"), TEXT("Tug_03"), TEXT("Tug_04"), TEXT("Tug_05"), TEXT("Tug_06"), TEXT("Tug_07"), TEXT("Tug_08"),
					TEXT("Tug_09"), TEXT("Tug_10"), TEXT("Tug_11"), TEXT("Tug_12"), TEXT("Tug_13"), TEXT("Tug_14"), TEXT("Tug_15"), TEXT("Tug_16"),
					TEXT("Tug_17"), TEXT("Tug_18"), TEXT("Tug_19"), TEXT("Tug_20"), TEXT("Tug_21"), TEXT("Tug_22"), TEXT("Tug_23"), TEXT("Tug_24")};
				for (const TCHAR* N : TugNames) Spots.Add({N, WatchTug});
			}
			// (the tug tour: a tracking camera every frame - owner 2026-11-21: the tested thing always in frame, a smooth
			//  cinematic move round it, up and down, following people and moving things; the spot pictures are taken from it)
			if (FParse::Param(FCommandLine::Get(), TEXT("PaxFlowTest")) && C2 > 15.f)
			{
				static bool bPaxStarted = false;
				if (!bPaxStarted) if (AADPPeople* Pp = AADPPeople::Get(GetWorld())) { bPaxStarted = true; Pp->StartWanderers(); ADP_LOG(TEXT("Tug tour: the passengers' trips started (-PaxFlowTest)")); }
			}
			if (FParse::Param(FCommandLine::Get(), TEXT("UITugShot")) && C2 > (bList ? 45.f : 251.f) - 1.f)
			{
				TArray<FVector> Pts; FVector Side(0, 1, 0);
				ATugs* Tg = ATugs::Get(GetWorld());
				// (-PaxFlowTest: the passengers too - the camera takes turns, 40 s on the vehicles' work, 40 s on a passenger)
				APaxFlow* Px = FParse::Param(FCommandLine::Get(), TEXT("PaxFlowTest")) ? APaxFlow::Find(GetWorld()) : nullptr;
				// (all done - the work over and everyone resting for 15 s: the last picture and out, no waiting for the clock)
				{ static float DoneFor = 0.f, ExitAt = -1.f; if (Tg && C2 > 300.f && ExitAt < 0.f && Tg->AllDone() && (!Px || Px->TestDone())) DoneFor += FMath::Clamp(C2 - B2, 0.f, 0.1f); else DoneFor = 0.f;
				  if (DoneFor > 15.f && ExitAt < 0.f) { ADP_LOG(TEXT("Tug tour: all done - ending the test")); Shot(TEXT("Tug_99_AllDone")); ExitAt = C2 + 4.f; }
				  if (ExitAt > 0.f && C2 >= ExitAt) ADP_SHOT_EXIT(); }
				static float SubjT = 0.f; SubjT += FMath::Clamp(C2 - B2, 0.f, 0.1f);
				bool bGot = false, bClose = false;
				if (Px && FMath::Fmod(SubjT, 80.f) >= 40.f && Px->WatchPoints(Pts, Side)) bGot = bClose = true;
				else if (Tg && Tg->WatchPoints(Pts, Side)) bGot = true;
				else if (Px && Px->WatchPoints(Pts, Side)) bGot = bClose = true;
				GTourTracking = bGot && Pts.Num();
				if (bGot && Pts.Num())
				{
					if (!Drone.IsValid()) EnterDrone();
					static FVector CamAt = FVector::ZeroVector; static float Orbit = 0.f; static bool bHave = false;
					const float Dt = FMath::Clamp(C2 - B2, 0.f, 0.1f);
					FBox Bx(Pts); const float Rad = FMath::Max(Bx.GetExtent().Size(), 500.f);
					// (owner 2026-11-21: at the check-in desks the camera jumped back and forth like crazy - the followed points, the
					//  side to look from and the wall pull-in all flipped from frame to frame. Now everything the camera aims by is
					//  smoothed: the middle eases after the subject (a new subject far away: a quick glide, never a cut), the side
					//  turns slowly, and the pull-in distance closes fast but opens again only slowly; the pull-in ignores people
					//  and bags - only walls, glass and ceilings count)
					static FVector SmMid = FVector::ZeroVector, SmSide = FVector(0, 1, 0); static float SmAllow = 900.f;
					const FVector RawMid = Bx.GetCenter();
					if (!bHave) { SmMid = RawMid; SmSide = Side.GetSafeNormal2D(); }
					SmMid = FMath::VInterpTo(SmMid, RawMid, Dt, FVector::Dist(SmMid, RawMid) > 3000.f ? 1.2f : 2.2f);
					{ const FVector S2 = Side.GetSafeNormal2D(); if (!S2.IsNearlyZero()) SmSide = (SmSide + (S2 - SmSide) * FMath::Min(1.f, Dt * 0.6f)).GetSafeNormal2D(); if (SmSide.IsNearlyZero()) SmSide = FVector(0, 1, 0); }
					const FVector Mid = SmMid;
					// (far enough for all of it in a 60 degree view with a margin; a slow orbit of +-35 degrees round the side)
					Orbit += Dt * 0.12f;
					const float Dist = Rad / FMath::Tan(FMath::DegreesToRadians(26.f)) + 300.f;
					const FVector Dir = SmSide.RotateAngleAxis(35.f * FMath::Sin(Orbit), FVector::UpVector);
					FVector Want = Mid + Dir * Dist + FVector(0, 0, 250.f + Dist * (0.32f + 0.08f * FMath::Sin(Orbit * 0.7f)));
					if (bClose)
					{
						// (a passenger, mostly indoors: close and low - 5-9 m off, 1.5-2 m above the feet, pulled in before any wall,
						//  glass or ceiling between the camera and them)
						const float Dc = FMath::Clamp(Rad / FMath::Tan(FMath::DegreesToRadians(26.f)) + 150.f, 500.f, 900.f);
						const float Hz = Bx.Min.Z + 170.f + 30.f * FMath::Sin(Orbit * 0.7f);
						FVector Far = Mid + Dir * Dc; Far.Z = Hz;
						const FVector From = Mid + FVector(0, 0, 60.f);
						float Allow = FVector::Dist(From, Far);
						FHitResult H; FCollisionQueryParams Q(TEXT("PaxCam"), false, GetOwningPawn()); if (Drone.IsValid()) Q.AddIgnoredActor(Drone.Get());
						if (AActor* Db = ADepartureBelts::Get(GetWorld())) Q.AddIgnoredActor(Db);   // (the bags and belts never push the camera)
						if (AActor* Ab = ABaggageBelts::Get(GetWorld())) Q.AddIgnoredActor(Ab);
						if (GetWorld()->SweepSingleByObjectType(H, From, Far, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(30.f), Q))
							Allow = FMath::Max(150.f, H.Distance - 40.f);
						SmAllow = Allow < SmAllow ? FMath::FInterpTo(SmAllow, Allow, Dt, 5.f) : FMath::FInterpTo(SmAllow, Allow, Dt, 0.5f);
						Want = From + (Far - From).GetSafeNormal() * SmAllow;
					}
					CamAt = bHave ? FMath::VInterpTo(CamAt, Want, Dt, 1.3f) : Want; bHave = true;
					if (ADroneCam* D = Drone.Get())
					{
						D->SetTestInput(0.f, 0.f, 0.f, false);
						D->SetActorLocation(CamAt, false, nullptr, ETeleportType::TeleportPhysics);
						if (APlayerController* PC = GetOwningPlayerController()) PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), (Mid - CamAt).Rotation(), Dt, 4.f));
					}
				}
			}
			for (int32 k = 0; k < Spots.Num(); ++k)
			{
				const float T = (bList ? 45.f : 251.f) + k * 22.f;
				// (the tracking camera has something: no cut to the spot - the picture is taken from the tracking view)
				if (B2 < T && C2 >= T && !(GTourTracking && FParse::Param(FCommandLine::Get(), TEXT("UITugShot")))) { if (Drone.IsValid()) LeaveDrone(); Spots[k].Go(); if (!FString(Spots[k].Name).Contains(TEXT("Holomap"))) HideUI(); }
				// (the map shot: the interface back and the full map with the mountain names, a few seconds before the picture)
				if (FString(Spots[k].Name).Contains(TEXT("Holomap")) && B2 < T + 14.f && C2 >= T + 14.f) { ShowUI(); bMiniAway = false; if (HoloMap.IsValid()) { if (!HoloMap->IsFull()) ToggleMap(); HoloMap->ShowPeaks(true); } }
				// (the map shot with the interface on it - HighResShot draws the world only)
				if (B2 < T + 20.f && C2 >= T + 20.f) { if (FString(Spots[k].Name).Contains(TEXT("Holomap"))) FScreenshotRequest::RequestScreenshot(Spots[k].Name, true, false); else Shot(Spots[k].Name); }
				// (the road tour's link-road spot: rays across the horizon, logging what stands up there - the black pyramids)
				if (k == 3 && FParse::Param(FCommandLine::Get(), TEXT("UIChablaisRoads")) && B2 < T + 18.f && C2 >= T + 18.f)
					if (APlayerController* PC = GetOwningPlayerController()) if (PC->PlayerCameraManager)
					{
						const FVector From = PC->PlayerCameraManager->GetCameraLocation(); const float Yaw0 = PC->PlayerCameraManager->GetCameraRotation().Yaw;
						for (float dy = -48.f; dy <= 48.f; dy += 0.5f)
							for (const float Pt : {0.15f, 0.4f, 0.8f})
							{
								const FVector Dir = FRotator(Pt, Yaw0 + dy, 0.f).Vector();
								FHitResult H; FCollisionQueryParams Q(TEXT("Pyramids"), true, GetOwningPawn());
								if (GetWorld()->LineTraceSingleByChannel(H, From, From + Dir * 3000000.0, ECC_Visibility, Q) && H.GetComponent())
								{
									static TSet<FString> Seen; const FString Key = H.GetComponent()->GetFullName().Left(160);
									if (H.ImpactPoint.Z - From.Z > 300.0 && H.Distance < 300000.0)
									{ Seen.Add(Key); FVector LL = FVector::ZeroVector; for (TActorIterator<ACesiumGeoreference> It(GetWorld()); It; ++It) { LL = ADPGeo::ToEarth(*It, H.ImpactPoint); break; }
									  ADP_LOG(TEXT("Pyramid probe: yaw %+.1f pitch %.2f hit %s (owner %s) at %.0f m, %.0f m above the eye, at %.6f N %.6f E %.1f m"), dy, Pt, *H.GetComponent()->GetName(), H.GetActor() ? *H.GetActor()->GetName() : TEXT("-"), H.Distance / 100.0, (H.ImpactPoint.Z - From.Z) / 100.0, LL.Y, LL.X, LL.Z); }
								}
							}
					}
			}
			{ const float End = (bList ? 45.f : 251.f) + 22.f * Spots.Num(); if (B2 < End && C2 >= End && !FParse::Param(FCommandLine::Get(), TEXT("UIPerfViews")) && !FString(FCommandLine::Get()).Contains(TEXT("-UIPerfViews="))) ADP_SHOT_EXIT(); }
		}

void AADPHUD::TestCoaches(float Before, float ShotClock)
{
	APlayerController* PC = GetOwningPlayerController();
	if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::HourOverride = FParse::Param(FCommandLine::Get(), TEXT("UICoachesNight")) ? 23.f : 13.f;   /* (-UICoachesNight: the shader cache's night pass) */ ASunClock::Refresh(); }
	const TArray<FTransform>& St = ARoadNetwork::BusStands;
	if (!PC || St.Num() == 0) { if (Before < 120.f && ShotClock >= 120.f) { ADP_LOG(TEXT("UICoaches: no stands")); ADP_SHOT_EXIT(); } return; }
	const int32 N = FMath::Min(St.Num(), 7);
	FVector Mid = FVector::ZeroVector; for (int32 i = 0; i < N; ++i) Mid += St[i].GetLocation(); Mid /= N;
	const FVector F = St[0].GetRotation().GetForwardVector(), Rt = St[0].GetRotation().GetRightVector();
	auto Look = [&](const FVector& Eye, const FVector& At)
	{
		if (AADPWalker* Wk = Cast<AADPWalker>(PC->GetPawn())) if (AActor* H = Wk->HumanActor()) H->SetActorHiddenInGame(true);
		if (APawn* MeP = PC->GetPawn())
		{
			MeP->SetActorEnableCollision(false);
			if (ACharacter* Ch = Cast<ACharacter>(MeP)) Ch->GetCharacterMovement()->DisableMovement();
			MeP->SetActorLocation(Eye - FVector(0, 0, 70.f), false, nullptr, ETeleportType::TeleportPhysics);
			PC->SetControlRotation((At - Eye).Rotation());
		}
	};
	// (the road side away from the terminal: the stands are on the road's right, the terminal beyond them)
	if (Before < 70.f && ShotClock >= 70.f) { Look(Mid - Rt * 5200.f + FVector(0, 0, 2600.f), Mid + FVector(0, 0, 150.f)); ADP_LOG(TEXT("UICoaches: %d stands, looking from above"), St.Num()); }
	if (Before < 76.f && ShotClock >= 76.f) PC->ConsoleCommand(TEXT("HighResShot 3840x2160 filename=Coaches-1-all-seven"), true);
	if (Before < 82.f && ShotClock >= 82.f) Look(St[0].GetLocation() - F * 1800.f - Rt * 700.f + FVector(0, 0, 260.f), Mid + FVector(0, 0, 160.f));
	if (Before < 88.f && ShotClock >= 88.f) PC->ConsoleCommand(TEXT("HighResShot 3840x2160 filename=Coaches-2-along-the-row"), true);
	// (from the terminal's side: the doors should be on this side)
	if (Before < 94.f && ShotClock >= 94.f) Look(Mid + Rt * 1500.f - F * 900.f + FVector(0, 0, 320.f), Mid + FVector(0, 0, 170.f));
	if (Before < 100.f && ShotClock >= 100.f) PC->ConsoleCommand(TEXT("HighResShot 3840x2160 filename=Coaches-3-terminal-side"), true);
	// (a wheel close up: the first coach's front wheels, both ends looked at from the road side)
	if (Before < 106.f && ShotClock >= 106.f) Look(St[0].GetLocation() + F * 370.f - Rt * 480.f + FVector(0, 0, 90.f), St[0].GetLocation() + F * 370.f - Rt * 110.f + FVector(0, 0, 50.f));
	if (Before < 111.f && ShotClock >= 111.f) PC->ConsoleCommand(TEXT("HighResShot 3840x2160 filename=Coaches-4-wheel-a"), true);
	if (Before < 114.f && ShotClock >= 114.f) Look(St[0].GetLocation() - F * 370.f - Rt * 480.f + FVector(0, 0, 90.f), St[0].GetLocation() - F * 370.f - Rt * 110.f + FVector(0, 0, 50.f));
	if (Before < 119.f && ShotClock >= 119.f) PC->ConsoleCommand(TEXT("HighResShot 3840x2160 filename=Coaches-5-wheel-b"), true);
	// (the aspens on the grass island, 13.75 m out from the stands: along the island at eye height, and from above)
	if (Before < 124.f && ShotClock >= 124.f) Look(Mid - Rt * 1375.f - F * 3200.f + FVector(0, 0, 230.f), Mid - Rt * 1375.f + F * 1800.f + FVector(0, 0, 300.f));
	if (Before < 129.f && ShotClock >= 129.f) PC->ConsoleCommand(TEXT("HighResShot 3840x2160 filename=Trees-1-along-the-island"), true);
	if (Before < 132.f && ShotClock >= 132.f) Look(Mid - Rt * 3200.f + FVector(0, 0, 1900.f), Mid - Rt * 1375.f + FVector(0, 0, 200.f));
	if (Before < 137.f && ShotClock >= 137.f) PC->ConsoleCommand(TEXT("HighResShot 3840x2160 filename=Trees-2-from-above"), true);
	if (Before < 143.f && ShotClock >= 143.f) ADP_SHOT_EXIT();
}

// -UICoachUse (owner, 2026-11-19, to-do 144): the parked coach's working parts - doors and bays open (the kneel), walking in
// for real (collision on, the hip-wide capsule), sitting down on a coach seat, the lamps at night, a mirror, the name plate
void AADPHUD::TestCoachUse(float Before, float ShotClock)
{
	// -CoachIKTest (owner, 2026-11-23): the coaches' driver, a short drive and two passengers (CoachIKTest.cpp) - command line only
	if (FParse::Param(FCommandLine::Get(), TEXT("CoachIKTest")))
	{
		if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Refresh(); }
		if (ADPCoachIKTestStep(GetOwningPlayerController(), ShotClock)) ADP_SHOT_EXIT();
		return;
	}
	APlayerController* PC = GetOwningPlayerController();
	ACoaches* Co = ACoaches::Find();
	APawn* MeP = PC ? PC->GetPawn() : nullptr;
	if (Before < 40.f && ShotClock >= 40.f) { if (bGame) ToggleGame(); ASunClock::HourOverride = 13.f; ASunClock::Refresh(); }
	if (!PC || !MeP || !Co || Co->Num() == 0) { if (Before < 120.f && ShotClock >= 120.f) { ADP_LOG(TEXT("UICoachUse: no coaches")); ADP_SHOT_EXIT(); } return; }
	const FTransform R = Co->RootOf(0);
	auto P = [&](float X, float Y, float Z) { return R.TransformPosition(FVector(X * 100.f, -Y * 100.f, Z * 100.f)); };   // (a Blender point on coach 0)
	ACharacter* Ch = Cast<ACharacter>(MeP);
	auto Look = [&](const FVector& Eye, const FVector& At, bool bFree)
	{
		if (AADPWalker* Wk = Cast<AADPWalker>(MeP)) if (AActor* H = Wk->HumanActor()) H->SetActorHiddenInGame(!bFree);
		MeP->SetActorEnableCollision(bFree);
		if (Ch) { if (bFree) Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking); else Ch->GetCharacterMovement()->DisableMovement(); }
		MeP->SetActorLocation(Eye - FVector(0, 0, 70.f), false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation((At - Eye).Rotation());
	};
	auto Shot = [&](float T, const TCHAR* Name) { if (Before < T && ShotClock >= T) { PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 3840x2160 filename=CoachUse-%s"), Name), true); ADP_LOG(TEXT("UICoachUse: picture %s"), Name); } };
	// 0. any coach part outside the coach's body (a part placed wrong): named, before and after the doors and bays move
	auto Stray = [&](const TCHAR* When)
	{
		TArray<ABabylonModel*> Ms; for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It) if (It->ModelName() == TEXT("AirportCoach")) { Ms.Add(*It); break; }
		if (!Ms.Num()) return;
		TArray<UInstancedStaticMeshComponent*> Ks; Ms[0]->GetComponents(Ks);
		const FTransform RW = Ms[0]->GetModelRoot()->GetComponentTransform();
		int32 N = 0, All = 0;
		for (UInstancedStaticMeshComponent* K : Ks)
			for (int32 i = 0; K->GetStaticMesh() && i < K->GetInstanceCount(); ++i)
			{
				FTransform T; if (!K->GetInstanceTransform(i, T, true)) continue;
				++All;
				const FBox B = K->GetStaticMesh()->GetBoundingBox().TransformBy(T).TransformBy(RW.Inverse());
				if (B.Min.Y < -162.f || B.Max.Y > 162.f || B.Max.Z > 400.f || B.Min.Z < -20.f) if (N++ < 25) ADP_LOG(TEXT("UICoachUse: %s stray part %s #%d y %.0f..%.0f z %.0f..%.0f x %.0f..%.0f"), When, *K->GetStaticMesh()->GetName(), i, B.Min.Y, B.Max.Y, B.Min.Z, B.Max.Z, B.Min.X, B.Max.X);
			}
		ADP_LOG(TEXT("UICoachUse: %s - %d of %d parts reach outside the body"), When, N, All);
	};
	if (Before < 50.f && ShotClock >= 50.f) Stray(TEXT("parked"));
	if (Before < 66.f && ShotClock >= 66.f) Stray(TEXT("doors+bays open"));
	// -UISavers (to-do 149): the frame savers switched live at the outdoor view, 6 s each, the frame time of each state
	if (FParse::Param(FCommandLine::Get(), TEXT("UISavers")))
	{
		static double Ms[6] = {0}; static int32 Fr[6] = {0};
		static const TCHAR* Names[6] = {TEXT("all off"), TEXT("upscaler"), TEXT("upscaler + clouds"), TEXT("upscaler + clouds + lighting"), TEXT("clouds + lighting"), TEXT("all off again")};
		const bool States[6][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {1, 1, 1}, {0, 1, 1}, {0, 0, 0}};
		if (Before < 50.f && ShotClock >= 50.f) Look(P(10.f, -7.f, 2.2f), P(0.f, 0.f, 1.5f), false);
		for (int32 k = 0; k < 6; ++k)
		{
			const float T0 = 52.f + k * 8.f;
			if (Before < T0 && ShotClock >= T0) { ADPEffects::Set(ADPEffects::Upscaler, States[k][0], 1.f, GetWorld()); ADPEffects::Set(ADPEffects::FastClouds, States[k][1], 1.f, GetWorld()); ADPEffects::Set(ADPEffects::FastLighting, States[k][2], 1.f, GetWorld()); }
			if (ShotClock >= T0 + 2.f && ShotClock < T0 + 8.f) { Ms[k] += GetWorld()->GetDeltaSeconds() * 1000.0; ++Fr[k]; }
			if (Before < T0 + 7.f && ShotClock >= T0 + 7.f) PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1920x540 filename=Savers-%d"), k), true);
		}
		if (Before < 101.f && ShotClock >= 101.f)
		{
			for (int32 k = 0; k < 6; ++k) ADP_LOG(TEXT("UISavers: %-30s %.1f ms (%.0f fps)"), Names[k], Fr[k] ? Ms[k] / Fr[k] : 0.0, Fr[k] && Ms[k] > 0 ? 1000.0 * Fr[k] / Ms[k] : 0.0);
			ADP_SHOT_EXIT();
		}
		return;
	}
	// 1. both doors and two bays open - the coach kneels on its door side
	if (Before < 56.f && ShotClock >= 56.f) { Co->SetDoor(0, 0, true); Co->SetDoor(0, 1, true); Co->SetBay(0, 0, true); Co->SetBay(0, 4, true); Co->SetLamps(0, ACoaches::Tail | ACoaches::Hazard); }
	if (Before < 62.f && ShotClock >= 62.f) Look(P(10.f, -7.f, 2.2f), P(0.f, 0.f, 1.5f), false);
	Shot(67.f, TEXT("1-doors-open"));
	// (to-do 149: the graphics card's own pass-by-pass times of this outdoor view, into the log - -UIProfileGPU)
	if (Before < 70.f && ShotClock >= 70.f && FParse::Param(FCommandLine::Get(), TEXT("UIProfileGPU"))) PC->ConsoleCommand(TEXT("ProfileGPU"), true);
	if (Before < 70.f && ShotClock >= 70.f) Look(P(1.2f, -4.2f, 1.2f), P(-0.9f, -1.0f, 0.8f), false);
	Shot(75.f, TEXT("2-bay-open"));
	// 2. walking in for real: from outside the front door, through it and up its steps (collision on)
	FVector DAt, DOut; Co->DoorSpot(0, 0, DAt, DOut);
	if (Before < 78.f && ShotClock >= 78.f) { Look(DAt + DOut * 160.f + FVector(0, 0, 160.f), DAt - DOut * 200.f + FVector(0, 0, 160.f), true); ADP_LOG(TEXT("UICoachUse: at the front door, walking in")); }
	if (ShotClock >= 79.f && ShotClock < 86.f && Ch)
	{
		const FVector Goal = DAt - DOut * 150.f;   // (inside, on the floor by the guide's seat)
		const FVector To = (Goal - MeP->GetActorLocation()).GetSafeNormal2D();
		Ch->AddMovementInput(To, 1.f);
		PC->SetControlRotation(To.Rotation());
	}
	if (Before < 86.f && ShotClock >= 86.f) { int32 Wc = -1; const bool bIn = Co->IsInside(MeP->GetActorLocation() - FVector(0, 0, MeP->GetSimpleCollisionHalfHeight()), &Wc); ADP_LOG(TEXT("UICoachUse: walked in? %s (coach %d), feet %.0f cm over the road, capsule radius %.0f"), bIn ? TEXT("YES") : TEXT("no"), Wc, MeP->GetActorLocation().Z - MeP->GetSimpleCollisionHalfHeight() - DAt.Z, Ch ? Ch->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.f); }
	if (Before < 87.f && ShotClock >= 87.f) { PC->SetControlRotation((P(-6.f, 0.f, 2.6f) - MeP->GetActorLocation()).Rotation()); }
	Shot(89.f, TEXT("3-inside-walked-in"));
	// 3. sitting down: by a seat inside, E
	if (Before < 92.f && ShotClock >= 92.f)
	{
		int32 Best = INDEX_NONE; float BD = 1e9f; const FVector Want = P(1.4f, -0.48f, 1.85f);
		for (int32 i = 0; i < ASeats::Count(); ++i) { FVector SA, SF; float SH; if (ASeats::SeatOf(i, SA, SF, SH) && Co->IsInside(SA)) { const float D = FVector::Dist(SA, Want); if (D < BD) { BD = D; Best = i; } } }
		// (in the aisle beside it - in front of a coach seat is the next seat's back - on the floor, facing the seat)
		FVector BSA, BSF; float BSH;
		if (Best != INDEX_NONE && ASeats::SeatOf(Best, BSA, BSF, BSH))
		{
			const FVector L = R.InverseTransformPosition(BSA);
			const FVector Aisle = R.TransformPosition(FVector(L.X + 15.f, 0.f, L.Z - BSH + 96.f));
			if (Ch) Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			MeP->SetActorEnableCollision(true); MeP->SetActorLocation(Aisle, false, nullptr, ETeleportType::TeleportPhysics);
			PC->SetControlRotation(FRotator(-10.f, (BSA - Aisle).Rotation().Yaw, 0.f));
		}
		int32 InCoach = 0; for (int32 i = 0; i < ASeats::Count(); ++i) { FVector SA, SF; float SH; if (ASeats::SeatOf(i, SA, SF, SH) && Co->IsInside(SA)) ++InCoach; }
		ADP_LOG(TEXT("UICoachUse: %d seats found inside the coaches; standing by seat %d"), InCoach, Best);
	}
	if (Before < 94.f && ShotClock >= 94.f) ADP_LOG(TEXT("UICoachUse: sit down (E) - %s"), ASeats::Interact(MeP) ? TEXT("sitting") : TEXT("no seat in reach"));
	Shot(99.f, TEXT("4-seated"));
	if (Before < 101.f && ShotClock >= 101.f && ASeats::IsSitting()) ASeats::Interact(MeP);
	// 4. the lamps at night; 5. a mirror close; 6. the name plate
	if (Before < 104.f && ShotClock >= 104.f) { ASunClock::HourOverride = 23.f; ASunClock::Refresh(); Co->SetLamps(0, ACoaches::LowBeam | ACoaches::HighBeam | ACoaches::Tail | ACoaches::TurnLeft); Co->SetDoor(0, 0, false); Co->SetDoor(0, 1, false); Co->SetBay(0, 0, false); Co->SetBay(0, 4, false); }
	if (Before < 106.f && ShotClock >= 106.f) Look(P(19.f, -5.5f, 1.7f), P(6.f, 0.f, 1.0f), false);
	Shot(112.f, TEXT("5-lamps-night"));
	if (Before < 114.f && ShotClock >= 114.f) { ASunClock::HourOverride = 13.f; ASunClock::Refresh(); Look(P(7.4f, -2.2f, 2.9f), P(6.6f, -1.45f, 2.75f), false); }
	Shot(119.f, TEXT("6-mirror"));
	if (Before < 121.f && ShotClock >= 121.f) Look(P(-8.4f, 0.4f, 2.4f), P(-6.45f, 0.f, 2.34f), false);
	Shot(126.f, TEXT("7-name-plate"));
	// 7. what the real beams and the mirrors cost: frame time, 4 s each, at night by coach 0's front, beams and mirrors on /
	// real beams off / mirrors off too (no pictures taken in these windows)
	static double Ms[3] = {0, 0, 0}; static int32 Fr[3] = {0, 0, 0};
	if (Before < 128.f && ShotClock >= 128.f) { ASunClock::HourOverride = 23.f; ASunClock::Refresh(); Co->SetLamps(0, ACoaches::LowBeam | ACoaches::Tail); Look(P(14.f, -3.5f, 1.7f), P(6.f, 0.f, 1.0f), false); }
	for (int32 k = 0; k < 3; ++k)
		if (ShotClock >= 130.f + k * 5.f && ShotClock < 134.f + k * 5.f) { Ms[k] += GetWorld()->GetDeltaSeconds() * 1000.0; ++Fr[k]; ACoaches::bNoRealBeams = k >= 1; ACoaches::bNoMirrors = k >= 2; }
	if (Before < 146.f && ShotClock >= 146.f)
	{
		auto Avg = [&](int32 k) { return Fr[k] ? Ms[k] / Fr[k] : 0.0; };
		ADP_LOG(TEXT("UICoachUse: frame time at night by the coach - beams (2 real lights) + mirrors %.2f ms (%.0f fps); real beams off %.2f ms (%.0f fps); mirrors off too %.2f ms (%.0f fps)"),
			Avg(0), Avg(0) > 0 ? 1000.0 / Avg(0) : 0.0, Avg(1), Avg(1) > 0 ? 1000.0 / Avg(1) : 0.0, Avg(2), Avg(2) > 0 ? 1000.0 / Avg(2) : 0.0);
		ACoaches::bNoRealBeams = ACoaches::bNoMirrors = false;
	}
	if (Before < 148.f && ShotClock >= 148.f) ADP_SHOT_EXIT();
}
