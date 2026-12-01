// The hire cards (owner 12-01): a native page over the tablet's, the computers' and the phone's screen, opened from the
// Crew screen's "Looking for work" (ue.adp.hire(area); the web list of candidates moved here - no web layer, owner's rule).
// One card per person looking for work (one area of ADPCrew, or everyone): their portrait - the face they will wear in the
// 3D airport (FADPPerson::Face, given by UStaffPeople::FaceEveryone in the same 'crew' call the Crew screen makes), a
// 512x512 picture Content/Data/Portraits/<face>.png made by Tools/make_portraits.py; no picture yet: their initials as
// before - name, job, age, home, hours, languages, notice, rating, type ratings, strong and weak points once interviewed,
// Interview and Hire at their asking wage through the very same simulation calls (UADPBridge::Sim). A picture shows the
// face as built: a person who wears it with another look (hair, beard, clothes shade) has that said under it.
// Built again once a second only when something shown changed.
#include "UI/ADPHUD.h"
#include "UI/ADPBridge.h"
#include "StaffPeople.h"
#include "Sim/ADPCrew.h"
#include "ADPLog.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

namespace
{
	const FLinearColor HpPanel(0.02f, 0.05f, 0.09f, 0.96f), HpRow(0.05f, 0.11f, 0.18f, 1.f), HpBadge(0.10f, 0.22f, 0.34f, 1.f);
	const FLinearColor HpInk(0.85f, 0.94f, 1.f), HpDim(0.55f, 0.68f, 0.78f), HpGold(0.96f, 0.71f, 0.27f), HpBad(1.f, 0.42f, 0.36f), HpGood(0.45f, 0.9f, 0.55f);
	constexpr float HpPic = 84.f;   // (the portrait on the card, slate units; the file is 512 square)

	FSlateFontInfo HpFont(int32 Size, const char* Kind = "Regular") { return FCoreStyle::GetDefaultFontStyle(Kind, Size); }
	TSharedRef<SWidget> HpText(const FString& S, const FLinearColor& C, int32 Size = 12, const char* Kind = "Regular")
	{
		return SNew(STextBlock).Text(FText::FromString(S)).ColorAndOpacity(C).Font(HpFont(Size, Kind)).AutoWrapText(true);
	}
	FString HpMoney(double V)
	{
		FString D = FString::Printf(TEXT("%lld"), (long long)FMath::RoundToDouble(FMath::Abs(V))), R;
		for (int32 i = 0; i < D.Len(); ++i) { if (i && (D.Len() - i) % 3 == 0) R += TEXT(","); R += D[i]; }
		return (V < 0 ? TEXT("-$") : TEXT("$")) + R;
	}
	FString HpInitials(const FString& Name)
	{
		TArray<FString> W; Name.ParseIntoArrayWS(W);
		FString R; for (const FString& X : W) { if (R.Len() >= 2) break; if (!X.IsEmpty()) R.AppendChar(FChar::ToUpper(X[0])); }
		return R;
	}
	FString HpList(const TSharedPtr<FJsonObject>& O, const TCHAR* Field, const TCHAR* Sep)
	{
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr; FString R;
		if (O->TryGetArrayField(Field, A)) for (const TSharedPtr<FJsonValue>& V : *A) { if (!R.IsEmpty()) R += Sep; R += V->AsString(); }
		return R;
	}

	// the portraits loaded so far (kept for the game's life: one small texture per face shown)
	struct FHpPortrait { TStrongObjectPtr<UTexture2D> Tex; TSharedPtr<FSlateBrush> Brush; };
	TMap<FString, FHpPortrait>& HpPortraits() { static TMap<FString, FHpPortrait> M; return M; }
	const FSlateBrush* HpPortraitOf(const FString& Face)
	{
		if (Face.IsEmpty()) return nullptr;
		if (const FHpPortrait* Have = HpPortraits().Find(Face)) return Have->Brush.Get();
		FHpPortrait& Pt = HpPortraits().Add(Face);   // (a failed load is kept as none: not tried every rebuild)
		const FString File = UStaffPeople::PortraitFile(Face);
		if (File.IsEmpty()) return nullptr;
		UTexture2D* T = FImageUtils::ImportFileAsTexture2D(File);
		if (!T) { ADP_WARN(TEXT("Hire page: the portrait %s could not be read - initials instead"), *File); return nullptr; }
		T->SRGB = true; T->UpdateResource();
		Pt.Tex = TStrongObjectPtr<UTexture2D>(T);
		Pt.Brush = MakeShared<FSlateBrush>();
		Pt.Brush->SetResourceObject(T); Pt.Brush->ImageSize = FVector2D(HpPic, HpPic); Pt.Brush->DrawAs = ESlateBrushDrawType::Image;
		if (T->GetSizeX() != 512 || T->GetSizeY() != 512) ADP_WARN(TEXT("Hire page: portrait %s is %dx%d, not 512x512 - shown scaled"), *File, T->GetSizeX(), T->GetSizeY());
		return Pt.Brush.Get();
	}
}

class SHirePage : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHirePage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, AADPHUD* InHud, const FString& InArea)
	{
		Hud = InHud; Area = InArea;
		FString Title = TEXT("Looking for work");
		for (const ADPCrew::FArea& Ar : ADPCrew::Areas()) if (Area == Ar.Id) Title = FString::Printf(TEXT("Looking for work: %s"), Ar.Label);
		ChildSlot
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(HpPanel).Padding(FMargin(22.f, 16.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[HpText(Title, HpGold, 20, "Bold")]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)
					[SNew(STextBlock).Font(HpFont(13, "Bold")).ColorAndOpacity(HpInk).Text_Lambda([this]() { return FText::FromString(MoneyLine); })]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SButton).OnClicked_Lambda([this]() { if (AADPHUD* H = Hud.Get()) H->CloseHire(); return FReply::Handled(); })
						[HpText(TEXT("Close  (Esc)"), HpInk, 12, "Bold")]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[HpText(TEXT("Interview before you hire to see their strong and weak points. The picture is the face they will have at work in the airport."), HpDim, 11)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[SNew(STextBlock).Font(HpFont(12)).AutoWrapText(true).ColorAndOpacity_Lambda([this]() { return FSlateColor(bSayBad ? HpBad : HpGood); }).Text_Lambda([this]() { return FText::FromString(Say); })]
				+ SVerticalBox::Slot().FillHeight(1.f)[SAssignNew(Scroll, SScrollBox)]
			]
		];
		Rebuild();
		RegisterActiveTimer(1.f, FWidgetActiveTimerDelegate::CreateSP(this, &SHirePage::Tock));
	}

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& G, const FKeyEvent& K) override
	{
		if (K.GetKey() == EKeys::Escape || K.GetKey() == EKeys::Gamepad_FaceButton_Right) { if (AADPHUD* H = Hud.Get()) H->CloseHire(); return FReply::Handled(); }
		return SCompoundWidget::OnKeyDown(G, K);
	}

private:
	TWeakObjectPtr<AADPHUD> Hud; FString Area; TSharedPtr<SScrollBox> Scroll; FString MoneyLine, Say, LastSig; bool bSayBad = false; float SayLeft = 0.f;

	EActiveTimerReturnType Tock(double, float)
	{
		AADPHUD* H = Hud.Get(); if (!H) return EActiveTimerReturnType::Stop;
		// (one page over the device at a time: the Maintenance or Vehicles page opened over it puts it away - hidden here, its
		// content replaced at the next OpenHire; not torn down inside its own timer)
		if (H->bHirePage && (H->bMaintPage || H->bVehiclesPage)) { H->bHirePage = false; ADP_LOG(TEXT("Hire page: put away for another page")); return EActiveTimerReturnType::Stop; }
		if (H->bHirePage) Rebuild();
		if (SayLeft > 0.f && (SayLeft -= 1.f) <= 0.f) Say.Reset();
		return EActiveTimerReturnType::Continue;
	}

	TSharedPtr<FJsonObject> Ask(const FString& Action, const FString& Arg) const
	{
		AADPHUD* H = Hud.Get(); if (!H) return nullptr;
		TSharedPtr<FJsonObject> O;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(H->SimCall(Action, Arg)), O) || !O.IsValid()) { ADP_WARN(TEXT("Hire page: no answer to %s %s"), *Action, *Arg); return nullptr; }
		return O;
	}

	void Do(const FString& Action, const FString& Arg, const FString& Name, const TCHAR* Done)
	{
		const TSharedPtr<FJsonObject> O = Ask(Action, Arg);
		const bool bOk = O.IsValid() && O->GetBoolField(TEXT("ok"));
		FString Why; if (O.IsValid()) O->TryGetStringField(TEXT("why"), Why);
		Say = bOk ? FString::Printf(TEXT("%s: %s"), Done, *Name) : FString::Printf(TEXT("Not done (%s): %s"), *Name, Why.IsEmpty() ? TEXT("no answer") : *Why);
		bSayBad = !bOk; SayLeft = 6.f;
		ADP_LOG(TEXT("Hire page: %s %s (%s) - %s"), *Action, *Name, *Arg, bOk ? TEXT("done") : *Why);
		LastSig.Reset(); Rebuild();
	}

	TSharedRef<SWidget> Picture(const FString& Face, const FString& Name) const
	{
		if (const FSlateBrush* B = HpPortraitOf(Face))
			return SNew(SBox).WidthOverride(HpPic).HeightOverride(HpPic)[SNew(SImage).Image(B)];
		return SNew(SBox).WidthOverride(HpPic).HeightOverride(HpPic)
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(HpBadge).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[SNew(STextBlock).Text(FText::FromString(HpInitials(Name))).ColorAndOpacity(HpInk).Font(HpFont(24, "Bold"))]
			];
	}

	void Rebuild()
	{
		AADPHUD* H = Hud.Get(); if (!H || !Scroll.IsValid()) return;
		const TSharedPtr<FJsonObject> D = Ask(TEXT("crew"), FString());
		if (!D.IsValid() || !D->GetBoolField(TEXT("ok")))
		{
			if (LastSig != TEXT("-")) { LastSig = TEXT("-"); Scroll->ClearChildren(); Scroll->AddSlot()[HpText(TEXT("No career is running."), HpDim, 13)]; }
			return;
		}
		MoneyLine = FString::Printf(TEXT("%s in the bank"), *HpMoney(D->GetNumberField(TEXT("balance"))));
		const TArray<TSharedPtr<FJsonValue>>* Pool = nullptr; D->TryGetArrayField(TEXT("pool"), Pool);
		TArray<TSharedPtr<FJsonObject>> L;
		if (Pool) for (const TSharedPtr<FJsonValue>& V : *Pool)
		{
			const TSharedPtr<FJsonObject> P = V.IsValid() ? V->AsObject() : nullptr; if (!P) continue;
			const ADPCrew::FRole* R = ADPCrew::Role(P->GetStringField(TEXT("role")));
			if (!Area.IsEmpty() && (!R || Area != R->Area)) continue;
			L.Add(P);
		}
		FString Sig = MoneyLine;
		for (const TSharedPtr<FJsonObject>& P : L) Sig += FString::Printf(TEXT("|%s,%s,%d,%d"), *P->GetStringField(TEXT("id")), *P->GetStringField(TEXT("face")), int32(P->GetNumberField(TEXT("look"))), P->GetBoolField(TEXT("interviewed")) ? 1 : 0);
		if (Sig == LastSig) return;
		LastSig = Sig;
		Scroll->ClearChildren();
		if (!L.Num()) { Scroll->AddSlot()[HpText(TEXT("Nobody is looking for this work right now. New people come every few hours, or place an advert on the Crew screen."), HpDim, 13)]; return; }
		for (const TSharedPtr<FJsonObject>& P : L) Scroll->AddSlot().Padding(0, 2, 0, 2)[Card(P)];
	}

	TSharedRef<SWidget> Card(const TSharedPtr<FJsonObject>& P)
	{
		const FString Id = P->GetStringField(TEXT("id")), Name = P->GetStringField(TEXT("name")), Face = P->GetStringField(TEXT("face"));
		FString Rank; P->TryGetStringField(TEXT("rank"), Rank); if (Rank.IsEmpty()) Rank = ADPCrew::RoleName(P->GetStringField(TEXT("role")));
		FString Home, Base, Contract, LookText; P->TryGetStringField(TEXT("home"), Home); P->TryGetStringField(TEXT("base"), Base); P->TryGetStringField(TEXT("contract"), Contract); P->TryGetStringField(TEXT("lookText"), LookText);
		const bool bIv = P->GetBoolField(TEXT("interviewed"));
		const double Hours = P->GetNumberField(TEXT("hours")), Asks = P->GetNumberField(TEXT("asks")) > 0 ? P->GetNumberField(TEXT("asks")) : P->GetNumberField(TEXT("salary"));
		const FString Who = FString::Printf(TEXT("%s, %s, %d%s%s"), *Rank, P->GetBoolField(TEXT("woman")) ? TEXT("she") : TEXT("he"), int32(P->GetNumberField(TEXT("age"))),
			Base.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(", based %s"), *Base), Home.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(", lives in %s"), *Home));
		FString More = Hours > 0 ? FString::Printf(TEXT("%s flight hours · "), *HpMoney(Hours).RightChop(1)) : FString();
		More += HpList(P, TEXT("languages"), TEXT(", "));
		if (Contract == TEXT("part")) More += TEXT(" · part time");
		More += FString::Printf(TEXT(" · notice %d days · rating %.1f · level %d"), int32(P->GetNumberField(TEXT("noticeDays"))), P->GetNumberField(TEXT("rating")), int32(P->GetNumberField(TEXT("level"))));
		const FString Types = HpList(P, TEXT("types"), TEXT("  "));

		TSharedRef<SVerticalBox> Mid = SNew(SVerticalBox);
		Mid->AddSlot().AutoHeight()[HpText(Name, HpInk, 14, "Bold")];
		Mid->AddSlot().AutoHeight()[HpText(Who, HpDim, 11)];
		Mid->AddSlot().AutoHeight()[HpText(More, HpDim, 11)];
		if (!Types.IsEmpty()) Mid->AddSlot().AutoHeight()[HpText(Types, HpGold, 11, "Bold")];
		if (bIv) Mid->AddSlot().AutoHeight().Padding(0, 2, 0, 0)[HpText(FString::Printf(TEXT("Strong: %s · Weak: %s"), *P->GetStringField(TEXT("strengths")), *P->GetStringField(TEXT("weaknesses"))), HpGood, 11)];
		// (the picture is the face as built; another look of it - hair, beard, clothes shade - said under it, only then)
		if (!LookText.IsEmpty() && HpPortraitOf(Face)) Mid->AddSlot().AutoHeight().Padding(0, 2, 0, 0)[HpText(FString::Printf(TEXT("In the airport: %s than the picture"), *LookText), HpDim, 10, "Italic")];

		TSharedRef<SVerticalBox> Btns = SNew(SVerticalBox);
		if (!bIv)
			Btns->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0, 0, 0, 4)
			[SNew(SButton).OnClicked_Lambda([this, Id, Name]() { Do(TEXT("interview"), Id, Name, TEXT("Interviewed")); return FReply::Handled(); })[HpText(TEXT("Interview"), HpInk, 12, "Bold")]];
		Btns->AddSlot().AutoHeight().HAlign(HAlign_Right)
			[SNew(SButton).OnClicked_Lambda([this, Id, Name]() { Do(TEXT("hire"), Id + TEXT("|"), Name, TEXT("Hired")); return FReply::Handled(); })[HpText(FString::Printf(TEXT("Hire at %s/wk"), *HpMoney(Asks)), HpGold, 12, "Bold")]];

		return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(HpRow).Padding(FMargin(10, 8))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 0, 12, 0)[Picture(Face, Name)]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Mid]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[Btns]
			];
	}
};

FString AADPHUD::SimCall(const FString& Action, const FString& Arg) { return Bridge ? Bridge->Sim(Action, Arg) : FString(); }

void AADPHUD::OpenHire(const FString& Area)
{
	if (!bDevice || !HireBox.IsValid()) { ADP_WARN(TEXT("Hire page: not opened - no device is up (%s)"), *Area); return; }
	if (bVehiclesPage) CloseVehicles();   // (one page over the device at a time)
	if (bMaintPage) CloseMaint();
	TSharedRef<SHirePage> P = SNew(SHirePage, this, Area);
	HireBox->SetContent(P);
	bHirePage = true;
	FSlateApplication::Get().SetKeyboardFocus(P, EFocusCause::SetDirectly);
	ADP_LOG(TEXT("Hire page: opened (%s)"), Area.IsEmpty() ? TEXT("everyone") : *Area);
}

void AADPHUD::CloseHire()
{
	if (!bHirePage) return;
	bHirePage = false;
	if (HireBox.IsValid()) HireBox->SetContent(SNullWidget::NullWidget);
	ADP_LOG(TEXT("Hire page: closed"));
}
