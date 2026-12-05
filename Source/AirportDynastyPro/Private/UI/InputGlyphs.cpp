// The controls table, the gamepad detection (Windows raw input device list: Sony 054C, Microsoft 045E, others) and the
// button badges, drawn by the game itself (coloured symbols, no makers' logos).
#include "UI/InputGlyphs.h"
#include "ADPLog.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

#pragma region The table
namespace ADPInput
{
	const TArray<FAction>& Actions()
	{
		static const TArray<FAction> A = {
			{TEXT("Walk"),            EKeys::Invalid,   TEXT("W A S D"), EKeys::Invalid,                   TEXT("Left stick"), TEXT("Left stick"), TEXT("Left stick"), TEXT("On foot")},
			{TEXT("Look round"),      EKeys::Invalid,   TEXT("Mouse"),   EKeys::Invalid,                   TEXT("Right stick"), TEXT("Right stick"), TEXT("Right stick"), TEXT("On foot")},
			{TEXT("Run"),             EKeys::LeftShift, TEXT("Shift"),   EKeys::Gamepad_LeftThumbstick,    TEXT("LS"), TEXT("L3"), TEXT("L stick press"), TEXT("On foot")},
			{TEXT("Jump"),            EKeys::SpaceBar,  TEXT("Space"),   EKeys::Gamepad_FaceButton_Bottom, TEXT("A"), TEXT("✕"), TEXT("Button 1"), TEXT("On foot")},
			{TEXT("Crouch"),          EKeys::C,         TEXT("C"),       EKeys::Gamepad_FaceButton_Right,  TEXT("B"), TEXT("○"), TEXT("Button 2"), TEXT("On foot")},
			{TEXT("Use or press"),    EKeys::E,         TEXT("E"),       EKeys::Gamepad_FaceButton_Left,   TEXT("X"), TEXT("□"), TEXT("Button 3"), TEXT("On foot")},
			{TEXT("Change view (your eyes / from behind; in a truck: driver's seat / behind it)"), EKeys::V, TEXT("V"), EKeys::Gamepad_DPad_Up, TEXT("D-pad up"), TEXT("D-pad up"), TEXT("D-pad up"), TEXT("On foot")},
			{TEXT("Siren on / off (in a fire truck)"), EKeys::B, TEXT("B"), EKeys::Gamepad_DPad_Left, TEXT("D-pad left"), TEXT("D-pad left"), TEXT("D-pad left"), TEXT("Fire truck")},
			{TEXT("Horn (in a vehicle)"), EKeys::T, TEXT("T"), EKeys::Invalid, TEXT("Hold B + D-pad up"), TEXT("Hold ○ + D-pad up"), TEXT("Hold button 2 + D-pad up"), TEXT("Driving")},
			{TEXT("High beams on / off (in a truck)"), EKeys::L, TEXT("L"), EKeys::Invalid, TEXT("Hold B + LB"), TEXT("Hold ○ + L1"), TEXT("Hold button 2 + left shoulder"), TEXT("Driving")},
			{TEXT("Blue warning lights on / off (in a fire truck)"), EKeys::N, TEXT("N"), EKeys::Gamepad_RightThumbstick, TEXT("RS"), TEXT("R3"), TEXT("R stick press"), TEXT("Fire truck")},
			{TEXT("Indicator left (in a truck; cancels itself after the turn)"), EKeys::Comma, TEXT(","), EKeys::Invalid, TEXT("Hold B + D-pad left"), TEXT("Hold ○ + D-pad left"), TEXT("Hold button 2 + D-pad left"), TEXT("Driving")},
			{TEXT("Indicator right (in a truck)"), EKeys::Period, TEXT("."), EKeys::Invalid, TEXT("Hold B + D-pad right"), TEXT("Hold ○ + D-pad right"), TEXT("Hold button 2 + D-pad right"), TEXT("Driving")},
			{TEXT("Hazard lights (in a truck)"), EKeys::F, TEXT("F"), EKeys::Invalid, TEXT("Hold B + D-pad down"), TEXT("Hold ○ + D-pad down"), TEXT("Hold button 2 + D-pad down"), TEXT("Driving")},
			{TEXT("Back from the menus (the Overview opens from your tablet or a PC)"), EKeys::G, TEXT("G"), EKeys::Gamepad_FaceButton_Top,    TEXT("Y"), TEXT("△"), TEXT("Button 4"), TEXT("Menus and interface")},
			{TEXT("Map"),             EKeys::M,         TEXT("M"),       EKeys::Gamepad_RightShoulder,     TEXT("RB"), TEXT("R1"), TEXT("Right shoulder"), TEXT("Menus and interface")},
			{TEXT("Hide UI"),         EKeys::H,         TEXT("H"),       EKeys::Gamepad_LeftShoulder,      TEXT("LB"), TEXT("L1"), TEXT("Left shoulder"), TEXT("Menus and interface")},
			{TEXT("Your tablet (take it up / put it away; E: its screen)"), EKeys::Tab, TEXT("Tab"), EKeys::Gamepad_DPad_Down, TEXT("D-pad down"), TEXT("D-pad down"), TEXT("D-pad down"), TEXT("On foot")},
			{TEXT("Settings"),        EKeys::F10,       TEXT("F10"),     EKeys::Gamepad_Special_Right,     TEXT("Menu"), TEXT("Options"), TEXT("Start"), TEXT("Menus and interface")},
			{TEXT("Performance"),     EKeys::P,         TEXT("P"),       EKeys::Invalid,                   TEXT("-"), TEXT("-"), TEXT("-"), TEXT("Menus and interface")},
			{TEXT("Free pointer (drag boxes)"), EKeys::MiddleMouseButton, TEXT("Middle mouse"), EKeys::Invalid, TEXT("-"), TEXT("-"), TEXT("-"), TEXT("Menus and interface")},
			{TEXT("Back / show UI"),  EKeys::Escape,    TEXT("Esc"),     EKeys::Invalid,                   TEXT("-"), TEXT("-"), TEXT("-"), TEXT("Menus and interface")},
			// the Buttons panel: its own key and button, used for nothing else on any device
			{TEXT("Buttons"),         EKeys::F1,        TEXT("F1"),      EKeys::Gamepad_Special_Left,      TEXT("View"), TEXT("Create"), TEXT("Select"), TEXT("Menus and interface")},
		};
		return A;
	}

	const FAction& BayDoorsAction()
	{
		static const FAction A = {TEXT("Bay doors open / close (fire station)"), EKeys::O, TEXT("O"), EKeys::Gamepad_DPad_Right, TEXT("D-pad right"), TEXT("D-pad right"), TEXT("D-pad right")};
		return A;
	}

	const FAction& DoorAction(bool bOpen)
	{
		// (owner's door rule: only sliding doors open by themselves - the rest with E / X)
		static const FAction Open = {TEXT("Open the door"), EKeys::E, TEXT("E"), EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("Square"), TEXT("X")};
		static const FAction Close = {TEXT("Close the door"), EKeys::E, TEXT("E"), EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("Square"), TEXT("X")};
		return bOpen ? Close : Open;
	}

	const FAction& UseAction(const FString& What, bool bOpen)
	{
		// (the same key as the doors - E / X - with the words for what it does)
		static TMap<FString, FAction> Made;
		const FString Key = What + (bOpen ? TEXT("1") : TEXT("0"));
		if (const FAction* A = Made.Find(Key)) return *A;
		const TCHAR* L = bOpen ? TEXT("Close the door") : TEXT("Open the door");
		if (What == TEXT("locker")) L = bOpen ? TEXT("Close the locker") : TEXT("Open the locker");
		else if (What == TEXT("drawer")) L = bOpen ? TEXT("Close the drawer") : TEXT("Open the drawer");
		else if (What == TEXT("flap")) L = bOpen ? TEXT("Close it") : TEXT("Open it");
		else if (What == TEXT("switch")) L = bOpen ? TEXT("Switch off") : TEXT("Switch on");
		else if (What == TEXT("curtain")) L = bOpen ? TEXT("Open the curtain") : TEXT("Draw the curtain");
		else if (What == TEXT("recline")) L = bOpen ? TEXT("Sit it up") : TEXT("Recline it");
		else if (What == TEXT("coffee")) L = bOpen ? TEXT("Pouring...") : TEXT("Make a coffee");
		return Made.Add(Key, FAction{L, EKeys::E, TEXT("E"), EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("Square"), TEXT("X")});
	}

	const FAction& PanelAction()
	{
		static const FAction A = {TEXT("Use the door panel"), EKeys::E, TEXT("E"), EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("Square"), TEXT("X")};
		return A;
	}

	const FAction& SeatAction(bool bSitting)
	{
		static const FAction Sit = {TEXT("Sit down"), EKeys::E, TEXT("E"), EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("Square"), TEXT("X")};
		static const FAction Up = {TEXT("Stand up"), EKeys::E, TEXT("E"), EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("Square"), TEXT("X")};
		return bSitting ? Up : Sit;
	}

	const TArray<FAction>& HoseActions(bool bHeld, bool bAtMount)
	{
		static const TArray<FAction> Held = {
			{TEXT("Spray water (wash hose)"), EKeys::Invalid, TEXT("Left mouse"), EKeys::Gamepad_RightTriggerAxis, TEXT("RT"), TEXT("R2"), TEXT("Right trigger")},
			{TEXT("Hang the hose back up"), EKeys::E, TEXT("E"), EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("Square"), TEXT("X")}};
		static const TArray<FAction> Take = {
			{TEXT("Take the wash hose"), EKeys::E, TEXT("E"), EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("Square"), TEXT("X")}};
		static const TArray<FAction> Away = {Held[0]};   // (hung up only at the wall mount)
		return bHeld ? (bAtMount ? Held : Away) : Take;
	}

	const TArray<FAction>& DroneActions()
	{
		static const TArray<FAction> A = {
			{TEXT("Fly forward, back, sideways (level)"), EKeys::Invalid, TEXT("W A S D"), EKeys::Invalid, TEXT("Left stick"), TEXT("Left stick"), TEXT("Left stick")},
			{TEXT("Up"),                    EKeys::SpaceBar,    TEXT("Space"),       EKeys::Gamepad_RightTrigger, TEXT("RT"), TEXT("R2"), TEXT("Right trigger")},
			{TEXT("Down"),                  EKeys::LeftControl, TEXT("Ctrl"),        EKeys::Gamepad_LeftTrigger,  TEXT("LT"), TEXT("L2"), TEXT("Left trigger")},
			{TEXT("Turn and tilt the view"), EKeys::Invalid,    TEXT("Mouse"),       EKeys::Invalid, TEXT("Right stick"), TEXT("Right stick"), TEXT("Right stick")},
			{TEXT("Faster / slower (steps)"), EKeys::Invalid,   TEXT("Mouse wheel"), EKeys::Invalid, TEXT("D-pad up / down"), TEXT("D-pad up / down"), TEXT("D-pad up / down")},
			{TEXT("Boost: much faster (hold)"), EKeys::LeftShift, TEXT("Shift"),     EKeys::Gamepad_LeftThumbstick, TEXT("LS"), TEXT("L3"), TEXT("L stick press")},
			{TEXT("Map"),                   EKeys::M,           TEXT("M"),           EKeys::Gamepad_RightShoulder, TEXT("RB"), TEXT("R1"), TEXT("Right shoulder")},
			{TEXT("Hide UI (back: Esc)"),   EKeys::H,           TEXT("H"),           EKeys::Gamepad_LeftShoulder, TEXT("LB"), TEXT("L1"), TEXT("Left shoulder")},
			{TEXT("Leave drone mode (back where you stood)"), EKeys::Escape, TEXT("Esc"), EKeys::Gamepad_FaceButton_Right, TEXT("B"), TEXT("○"), TEXT("Button 2")},
		};
		return A;
	}

	const TArray<FString>& Categories()
	{
		static const TArray<FString> C = {TEXT("On foot"), TEXT("Driving"), TEXT("Fire truck"), TEXT("Flying"),
			TEXT("At the airport"), TEXT("Menus and interface"), TEXT("Other")};
		return C;
	}

	FString CategoryOf(const FAction& A)
	{
		if (!A.Category.IsEmpty() && Categories().Contains(A.Category)) return A.Category;
		// a new key binding without a group: by the words in its name (the first match wins, the most particular first)
		const FString N = A.Name.ToLower();
		auto Has = [&N](std::initializer_list<const TCHAR*> Words) { for (const TCHAR* W : Words) if (N.Contains(W)) return true; return false; };
		if (Has({TEXT("fire truck"), TEXT("siren"), TEXT("blue light"), TEXT("ladder"), TEXT("water cannon")})) return TEXT("Fire truck");
		if (Has({TEXT("drone"), TEXT("fly"), TEXT("flying")})) return TEXT("Flying");
		if (Has({TEXT("truck"), TEXT(" car"), TEXT("car "),TEXT("vehicle"), TEXT("drive"), TEXT("steer"), TEXT("brake"), TEXT("gear"), TEXT("indicator"),
			TEXT("hazard"), TEXT("beam"), TEXT("headlight"), TEXT("wiper"), TEXT("horn"), TEXT("tow"), TEXT("bus")})) return TEXT("Driving");
		if (Has({TEXT("door"), TEXT("seat"), TEXT("sit "), TEXT("stand up"), TEXT("hose"), TEXT("panel"), TEXT("lift"), TEXT("knock"),
			TEXT("talk"), TEXT("buy"), TEXT("vending"), TEXT("pick up")})) return TEXT("At the airport");
		if (Has({TEXT("menu"), TEXT("map"), TEXT("settings"), TEXT(" ui"), TEXT("pointer"), TEXT("performance"), TEXT("screenshot"),
			TEXT("pause"), TEXT("phone"), TEXT("buttons")})) return TEXT("Menus and interface");
		if (Has({TEXT("walk"), TEXT("run"), TEXT("jump"), TEXT("crouch"), TEXT("look"), TEXT("view")})) return TEXT("On foot");
		return TEXT("Other");
	}

	TArray<FAction> AllForSettings()
	{
		TArray<FAction> All;
		auto Add = [&All](const FAction& A, const TCHAR* Group)
		{
			// each once: the same thing on the same key (Map, Hide UI in the drone) isn't listed again
			for (const FAction& B : All) if (B.Name == A.Name || (B.Name.StartsWith(TEXT("Hide UI")) && A.Name.StartsWith(TEXT("Hide UI")))) return;
			FAction C = A;
			if (C.Category.IsEmpty() && Group) C.Category = Group;
			All.Add(C);
		};
		for (const FAction& A : Actions()) Add(A, nullptr);
		for (const FAction& A : DroneActions()) Add(A, TEXT("Flying"));
		// the ones at things (all E / X): doors, seats, door panels, the wash hose
		Add(DoorAction(false), TEXT("At the airport"));
		Add(SeatAction(false), TEXT("At the airport"));
		Add(PanelAction(), TEXT("At the airport"));
		Add(HoseActions(false, false)[0], TEXT("At the airport"));
		for (const FAction& A : HoseActions(true, true)) Add(A, TEXT("At the airport"));
		for (FAction& A : All) A.Category = CategoryOf(A);
		return All;
	}

	const FAction* Find(const FString& Name)
	{
		return Actions().FindByPredicate([&](const FAction& A) { return A.Name == Name; });
	}

	bool CheckNoConflicts()
	{
		// also the keys bound in DefaultInput.ini for walking (W A S D, the sticks), which the table must never reuse
		TSet<FKey> Seen = {EKeys::W, EKeys::A, EKeys::S, EKeys::D};
		bool bOk = true;
		for (const FAction& A : Actions())
			for (const FKey& K : {A.Keyboard, A.Pad})
			{
				if (!K.IsValid()) continue;
				if (Seen.Contains(K)) { ADP_ERROR(TEXT("Controls: %s is used twice (again by %s)"), *K.ToString(), *A.Name); bOk = false; }
				Seen.Add(K);
			}
		return bOk;
	}
}
#pragma endregion

#pragma region The gamepad in use
namespace ADPInput
{
	EPad DetectPad()
	{
		// every raw input device's maker: Sony's gamepads are PlayStation, Microsoft's Xbox; any other gamepad generic
		UINT Count = 0;
		if (GetRawInputDeviceList(nullptr, &Count, sizeof(RAWINPUTDEVICELIST)) != 0 || Count == 0) return EPad::None;
		TArray<RAWINPUTDEVICELIST> List;
		List.SetNum(Count);
		if (GetRawInputDeviceList(List.GetData(), &Count, sizeof(RAWINPUTDEVICELIST)) == (UINT)-1) return EPad::None;
		EPad Found = EPad::None;
		for (const RAWINPUTDEVICELIST& D : List)
		{
			if (D.dwType != RIM_TYPEHID) continue;
			RID_DEVICE_INFO Info = {};
			Info.cbSize = sizeof(Info);
			UINT Size = sizeof(Info);
			if (GetRawInputDeviceInfoW(D.hDevice, RIDI_DEVICEINFO, &Info, &Size) == (UINT)-1) continue;
			// generic desktop gamepads and joysticks only (usage page 1, usage 4 or 5)
			if (Info.hid.usUsagePage != 1 || (Info.hid.usUsage != 4 && Info.hid.usUsage != 5)) continue;
			if (Info.hid.dwVendorId == 0x054C) return EPad::PlayStation;
			Found = Info.hid.dwVendorId == 0x045E ? EPad::Xbox : (Found == EPad::None ? EPad::Generic : Found);
		}
		// Xbox pads show up through XInput too (they may not be listed as HID gamepads)
		return Found;
	}

	bool& UsingPad() { static bool b = false; return b; }
	EPad& CurrentPad() { static EPad P = EPad::None; return P; }
}
#pragma endregion

#pragma region Badges
namespace ADPInput
{
	FString Label(const FAction& A, bool bPad, EPad Pad)
	{
		if (!bPad) return A.KeyboardLabel;
		return Pad == EPad::PlayStation ? A.PlayStationLabel : Pad == EPad::Xbox ? A.XboxLabel : A.GenericLabel;
	}

	static FLinearColor BadgeColour(const FAction& A, EPad Pad)
	{
		// the face buttons in their usual colours (Xbox: A green, B red, X blue, Y yellow; PlayStation: ✕ blue, ○ red, □ pink, △ green)
		const FKey K = A.Pad;
		if (Pad == EPad::Xbox)
		{
			if (K == EKeys::Gamepad_FaceButton_Bottom) return FLinearColor(0.2f, 0.62f, 0.2f);
			if (K == EKeys::Gamepad_FaceButton_Right) return FLinearColor(0.78f, 0.16f, 0.14f);
			if (K == EKeys::Gamepad_FaceButton_Left) return FLinearColor(0.12f, 0.36f, 0.8f);
			if (K == EKeys::Gamepad_FaceButton_Top) return FLinearColor(0.85f, 0.66f, 0.1f);
		}
		if (Pad == EPad::PlayStation)
		{
			if (K == EKeys::Gamepad_FaceButton_Bottom) return FLinearColor(0.35f, 0.55f, 0.95f);
			if (K == EKeys::Gamepad_FaceButton_Right) return FLinearColor(0.9f, 0.3f, 0.32f);
			if (K == EKeys::Gamepad_FaceButton_Left) return FLinearColor(0.9f, 0.45f, 0.75f);
			if (K == EKeys::Gamepad_FaceButton_Top) return FLinearColor(0.25f, 0.75f, 0.6f);
		}
		return FLinearColor(0.08f, 0.24f, 0.4f);
	}

	TSharedRef<SWidget> Glyph(const FAction& A, bool bPad, EPad Pad)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(bPad ? BadgeColour(A, Pad) : FLinearColor(0.08f, 0.24f, 0.4f))
			.Padding(FMargin(7, 2))
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
				.ColorAndOpacity(FLinearColor::White)
				.Text(FText::FromString(Label(A, bPad, Pad)))
			];
	}
}
#pragma endregion
