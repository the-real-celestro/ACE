#include "Mods/ACEPluginDesktop.h"
#include "Mods/ACEPluginPresentation.h"
#include "Mods/ACEPluginStyle.h"
#include "Mods/ACEPluginIcon.h"
#include "Mods/ACEActionDeckSubsystem.h"
#include "Mods/ACEActionDeckLayout.h"
#include "Mods/ACEPluginOrder.h"
#include "Mods/ACEPluginBarLayout.h"
#include "Widgets/Images/SImage.h"
#include "Mods/ACEPluginSubsystem.h"
#include "ACEClientSubsystem.h"
#include "ACEPlayerController.h"
#include "Mobile/ACEMobileWidget.h"
#include "ACERuntimeOptions.h"
#include "UI/ACEUIElementManager.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "ACELobbyArt.h"

namespace
{
    const FString BarId = TEXT("__bar");
    const FVector2D WaypointArrowFrameSize(290,225);
    void ResizeWaypointArrow(UACEPluginSubsystem& Host, FVector2D Delta, bool Save)
    {
        // Project the drag onto the frame diagonal so both axes resize the readout uniformly.
        const double Change = FVector2D::DotProduct(Delta, WaypointArrowFrameSize) / WaypointArrowFrameSize.SizeSquared();
        Host.SetWaypointArrowScale(Host.WaypointArrowScale() + Change, Save);
    }
    // Hunt Ledger was fixed-size; its old .size entry stored a snapshot with
    // editor chrome. Only new user resizes should override its automatic height.
    FString SizeKey(const FString& Id){return Id+(Id==TEXT("huntledger")?TEXT(".body_size"):TEXT(".size"));}
    FString PanelSizeKey(const FString& Id)
    {
        if(Id==TEXT("thirdeye"))return Id+TEXT(".slim_size");
        if(Id==TEXT("looteditor"))return Id+TEXT(".simple_size");
        return Id+((Id==TEXT("looteditor")||Id==TEXT("itemtools")||Id==TEXT("autocraft")||Id==TEXT("ucmmicro")||Id==TEXT("ucm.log")||Id==TEXT("thirdeye"))?TEXT(".compact_size"):TEXT(".size"));
    }
    const FButtonStyle& DockButtonStyle(){return FACEPluginStyle::Current()->DockButton;}
    TSharedRef<SWidget> DockIcon(const FString& Id)
    {return SNew(SBox).WidthOverride(26).HeightOverride(26)[SNew(SACEPluginIcon).Id(Id)];}
    TSharedRef<SWidget> WindowIcon(UACEPluginSubsystem* Host,const FString& Id)
    {
        if(Host)for(const auto& Plugin:Host->Plugins)
            if(Plugin->Id==Id)return SNew(SACEPluginBadge).Plugin(Plugin);
        return DockIcon(Id==TEXT("__manager")?TEXT("plugin.options"):Id);
    }
    TSharedRef<STextBlock> Caption(const FString& Text, int32 Size = 12)
    { return SNew(SACEPluginText).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle("Regular",Size)); }

    /** A launcher keeps its own contrast, rather than inheriting gold title-bar styling. */
    class SPluginLauncherButton : public SButton
    {
    public:
        using FArguments=SButton::FArguments;
        void Construct(const FArguments& Args){SButton::Construct(Args);}
        void SetIdentity(const FString& Id,TAttribute<bool> InOpen,bool InHorizontal,TAttribute<float> InOpacity)
        {Accent=SACEPluginIcon::Accent(Id);Open=InOpen;Horizontal=InHorizontal;Opacity=InOpacity;}
        void SetContextMenu(TFunction<FReply(const FGeometry&,const FPointerEvent&)> Callback){ContextMenu=MoveTemp(Callback);}
        virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E) override
        {
            if(E.GetEffectingButton()==EKeys::RightMouseButton&&ContextMenu)return ContextMenu(G,E);
            return SButton::OnMouseButtonDown(G,E);
        }
        static const FButtonStyle& ClearStyle()
        {
            static const FButtonStyle Style=[]
            {
                FButtonStyle S=FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
                S.SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource())
                    .SetDisabled(FSlateNoResource()).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0))
                    .SetNormalForeground(FLinearColor::White).SetHoveredForeground(FLinearColor::White).SetPressedForeground(FLinearColor::White);
                return S;
            }();return Style;
        }
        virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& G,const FSlateRect& Cull,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const override
        {
            const bool Selected=Open.Get(false),Hovered=IsHovered();
            const FLinearColor Fill(IsPressed()?FColor(9,19,33):Hovered?FColor(34,54,78):Selected?FColor(22,48,66):FColor(15,25,41));
            const FLinearColor Edge=Hovered?FLinearColor(FColor(227,240,255)):Selected?Accent:FLinearColor(FColor(90,111,141));
            const FLinearColor Background=Fill.CopyWithNewOpacity(Opacity.Get(1.f));
            const FLinearColor Outline=(Selected||Hovered)?Edge:Edge.CopyWithNewOpacity(Opacity.Get(1.f));
            const FSlateRoundedBoxBrush Tile(Background,5.f,Outline,Selected||Hovered?2.f:1.f);
            // MakeBox does not apply the brush's fill tint (SButton normally does).
            FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(),&Tile,ESlateDrawEffect::None,Background*Style.GetColorAndOpacityTint());
            if(Selected)
            {
                const FVector2D Size=G.GetLocalSize();
                const FSlateBrush* White=FCoreStyle::Get().GetBrush("WhiteBrush");
                const FVector2D At=Horizontal?FVector2D(8,Size.Y-4):FVector2D(1,8);
                const FVector2D Span=Horizontal?FVector2D(Size.X-16,3):FVector2D(3,Size.Y-16);
                FSlateDrawElement::MakeBox(Out,Layer+1,G.ToPaintGeometry(Span,FSlateLayoutTransform(At)),White,ESlateDrawEffect::None,Accent*Style.GetColorAndOpacityTint());
                // A separate white marker remains recognizable without color perception.
                FSlateDrawElement::MakeBox(Out,Layer+1,G.ToPaintGeometry(FVector2D(5,5),FSlateLayoutTransform(FVector2D(Size.X-10,5))),White,ESlateDrawEffect::None,Style.GetColorAndOpacityTint());
            }
            return SButton::OnPaint(Args,G,Cull,Out,Layer+2,Style,Enabled);
        }
    private:
        FLinearColor Accent=FLinearColor::White;
        TAttribute<bool> Open;
        TAttribute<float> Opacity;
        bool Horizontal=false;
        TFunction<FReply(const FGeometry&,const FPointerEvent&)> ContextMenu;
    };

    /** Codex window backdrop: retail title plaque (0x06004D26 header, 42px) over the lobby's tinted
     *  window body, a navy wash and a 1px gold border. Opacity fades all of it; text is unaffected. */
    class SCodexChrome : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SCodexChrome) : _Flat(false) {}
            SLATE_ARGUMENT(bool, Flat)
            SLATE_ARGUMENT(TSharedPtr<FACEPluginStyle>, Style)
            SLATE_ATTRIBUTE(bool, HeaderHidden)
        SLATE_END_ARGS()
        void Construct(const FArguments& Args){Style=Args._Style;HeaderHidden=Args._HeaderHidden;Flat=Args._Flat;SetVisibility(EVisibility::HitTestInvisible);}
        virtual FVector2D ComputeDesiredSize(float) const override {return FVector2D::ZeroVector;}
        virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& WidgetStyle,bool) const override
        {
            const FVector2D S=G.GetLocalSize();
            const float A=Style?Style->GetBackgroundOpacity():1.f;
            if(A<=0.f||S.X<8||S.Y<8)return Layer;
            const bool NoHeader=HeaderHidden.Get(false);
            const double HH=NoHeader?0.:FACEPluginStyle::HeaderHeight();
            const FLinearColor Mod=WidgetStyle.GetColorAndOpacityTint();
            const FSlateBrush* White=FCoreStyle::Get().GetBrush("WhiteBrush");
            auto Box=[&](const FSlateBrush* Brush,FVector2D Pos,FVector2D Size,FLinearColor Color)
            {if(Brush&&Size.X>0&&Size.Y>0)FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(Size,FSlateLayoutTransform(Pos)),Brush,ESlateDrawEffect::None,Color*Mod);};
            if(Flat)
            {
                Box(White,FVector2D::ZeroVector,S,FLinearColor(FColor(8,15,27)).CopyWithNewOpacity(A));
                const TArray<FVector2D> Border={FVector2D(.5,.5),FVector2D(S.X-.5,.5),FVector2D(S.X-.5,S.Y-.5),FVector2D(.5,S.Y-.5),FVector2D(.5,.5)};
                FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),Border,ESlateDrawEffect::None,FLinearColor(FColor(90,111,141)).CopyWithNewOpacity(A)*Mod,true,1.f);
                return Layer+1;
            }
            const FACELobbyArt* Art=ACELobbyArt::Get();
            const FLinearColor Fade(1,1,1,A);
            if(const FSlateBrush* Body=Art?ACELobbyArt::TintedWindowBody(FACEPluginStyle::WindowTint()):nullptr)
                Box(Body,FVector2D(0,HH),FVector2D(S.X,S.Y-HH),Fade);
            else Box(White,FVector2D(0,HH),FVector2D(S.X,S.Y-HH),FLinearColor(.006f,.014f,.04f,.92f*A));
            // Navy wash keeps small text legible over the art.
            FLinearColor Wash(FColor(4,9,22));Wash.A=.42f*A;
            Box(White,FVector2D(0,HH),FVector2D(S.X,S.Y-HH),Wash);
            TArray<FVector2D> Edge={FVector2D(.5,HH),FVector2D(.5,S.Y-.5),FVector2D(S.X-.5,S.Y-.5),FVector2D(S.X-.5,HH)};
            if(NoHeader)Edge.Add(FVector2D(.5,HH));
            if(!(Style&&Style->IsFrameHidden()))FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),Edge,ESlateDrawEffect::None,FACEPluginStyle::Gold(.5f*A)*Mod,true,1.f);
            if(!NoHeader&&Art)
            {
                const double K=HH/FACELobbyArt::WindowHeaderH,L=80*K,R=60*K;
                FSlateDrawElement::MakeBox(Out,Layer+1,G.ToPaintGeometry(FVector2D(L,HH),FSlateLayoutTransform()),&Art->WindowHeader[0],ESlateDrawEffect::None,Fade*Mod);
                FSlateDrawElement::MakeBox(Out,Layer+1,G.ToPaintGeometry(FVector2D(FMath::Max(0.,S.X-L-R),HH),FSlateLayoutTransform(FVector2D(L,0))),&Art->WindowHeader[1],ESlateDrawEffect::None,Fade*Mod);
                FSlateDrawElement::MakeBox(Out,Layer+1,G.ToPaintGeometry(FVector2D(R,HH),FSlateLayoutTransform(FVector2D(S.X-R,0))),&Art->WindowHeader[2],ESlateDrawEffect::None,Fade*Mod);
            }
            else if(!NoHeader)Box(White,FVector2D::ZeroVector,FVector2D(S.X,HH),FLinearColor(.12f,.07f,.03f,.95f*A));
            return Layer+1;
        }
    private:
        TSharedPtr<FACEPluginStyle> Style;
        bool Flat=false;
        TAttribute<bool> HeaderHidden;
    };

    class SPluginFrame : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SPluginFrame) : _Host(nullptr), _Frameless(false), _CompactWhenLocked(false), _Minimized(false) {}
            SLATE_ATTRIBUTE(FString, Title)
            SLATE_ARGUMENT(UACEPluginSubsystem*, Host)
            SLATE_ARGUMENT(FString, WindowId)
            SLATE_ARGUMENT(bool, Frameless)
            SLATE_ARGUMENT(TFunction<void(FVector2D,bool)>, Move)
            SLATE_ARGUMENT(TFunction<void(FVector2D,bool)>, Resize)
            SLATE_ARGUMENT(TFunction<void()>, Raise)
            SLATE_ARGUMENT(TFunction<void()>, Close)
            SLATE_ARGUMENT(bool, CompactWhenLocked)
            SLATE_ATTRIBUTE(bool, Locked)
            SLATE_ARGUMENT(TFunction<bool()>, CanManipulate)
            SLATE_ATTRIBUTE(bool, Minimized)
            SLATE_ARGUMENT(TFunction<void()>, ToggleMinimized)
            SLATE_ARGUMENT(TFunction<FReply(const FGeometry&,const FPointerEvent&)>, ContextMenu)
            /** Codex title plaque: icon on the ring and a caps subtitle under the title. */
            SLATE_ARGUMENT(TSharedPtr<SWidget>, Icon)
            SLATE_ATTRIBUTE(FString, Subtitle)
            SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_END_ARGS()
        void Construct(const FArguments& Args)
        {
            Host=Args._Host;Id=Args._WindowId;
            Retail=Host.IsValid()?FACEPluginStyle::Use(Host.Get(),Id):FACEPluginStyle::Current();
            ArtworkReady=Retail->HasDatArtwork();
            SetClipping(EWidgetClipping::ClipToBounds);
            Move = Args._Move; Resize = Args._Resize; Raise = Args._Raise;
            Locked=Args._Locked;
            Frameless=Args._Frameless;
            CanManipulate=Args._CanManipulate;ContextMenu=Args._ContextMenu;
            if(Frameless)
            {
                if(Id==TEXT("waypoint.arrow"))
                    ChildSlot[SNew(SOverlay)
                        +SOverlay::Slot()[Args._Content.Widget]
                        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[MakeResizeGrip()]];
                else ChildSlot[Args._Content.Widget];
                return;
            }
            auto Title = SNew(SHorizontalBox);
            const bool IsBar=bool(Args._ToggleMinimized);
            if(IsBar){ConstructBar(Args);return;}
            if(!IsBar&&Retail->Codex){ConstructCodex(Args);return;}
            if(IsBar)
            {
                Title->AddSlot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [SNew(SBox).WidthOverride(22).HeightOverride(2)
                    [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.6f,.65f,.7f))]];
                Title->AddSlot().AutoWidth()[SNew(SACEPluginButton).Cursor(EMouseCursor::Default).ContentPadding(FMargin(FACEPluginStyle::ChromeButtonPadding)).Tag(TEXT("PluginBarMinimize")).ButtonStyle(&DockButtonStyle()).IsFocusable(false)
                    .ToolTip(FACEPluginStyle::Tooltip(TAttribute<FText>::CreateLambda([Mini=Args._Minimized](){return FText::FromString(Mini.Get()?TEXT("Expand plugin bar"):TEXT("Minimize plugin bar"));})))
                    .OnClicked_Lambda([Toggle=Args._ToggleMinimized](){Toggle();return FReply::Handled();})
                    [SNew(SACEPluginText).Font(FCoreStyle::GetDefaultFontStyle("Bold",12))
                        .Text_Lambda([Mini=Args._Minimized](){return FText::FromString(Mini.Get()?TEXT("+"):TEXT("-"));})]];
            }
            else
            {
                if(Args._Icon)Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)
                    [SNew(SBox).WidthOverride(18).HeightOverride(18).Tag(TEXT("PluginFrameIcon"))
                        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[Args._Icon.ToSharedRef()]]];
                Title->AddSlot().FillWidth(1).VAlign(VAlign_Center)[SNew(SACEPluginText).Text_Lambda([Title=Args._Title]{return FText::FromString(Title.Get());}).Font(FCoreStyle::GetDefaultFontStyle("Regular",12))];
            }
            if(!IsBar&&Host.IsValid())Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0)
                [SNew(SBox).WidthOverride(20).HeightOverride(20)[SNew(SACEPluginButton).Cursor(EMouseCursor::Default).Tag(TEXT("PluginFrameSettings")).ContentPadding(FMargin(0))
                    .ButtonStyle(&Retail->DockButton).IsFocusable(false).ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Plugin settings"))))
                    .OnClicked_Lambda([H=Host,Window=Id]{if(H.IsValid())H->OpenPluginSettings(Window);return FReply::Handled();})
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[DockIcon(TEXT("plugin.options"))]]]];
            if(!IsBar&&Host.IsValid())Title->AddSlot().AutoWidth()[SNew(SACEPluginButton).Cursor(EMouseCursor::Default).ContentPadding(FMargin(FACEPluginStyle::ChromeButtonPadding)).Tag(TEXT("PluginFramePin"))
                .IsFocusable(false).ButtonStyle(&Retail->DockButton)
                .ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Pin and hide frame. Hold Quick-show pinned windows to move or unpin."))))
                .OnClicked_Lambda([H=Host,Window=Id]{if(H.IsValid())H->SetPluginWindowPinned(Window,!H->IsPluginWindowPinned(Window));return FReply::Handled();})
                [SNew(SACEPluginText).Font(FCoreStyle::GetDefaultFontStyle("Regular",12))
                    .Text_Lambda([H=Host,Window=Id]{return FText::FromString(H.IsValid()&&H->IsPluginWindowPinned(Window)?TEXT("Unpin"):TEXT("Pin"));})]];
            if (Args._Close) Title->AddSlot().AutoWidth()[SNew(SACEPluginButton).Cursor(EMouseCursor::Default).ContentPadding(FMargin(FACEPluginStyle::ChromeButtonPadding)).IsFocusable(false).ButtonStyle(&DockButtonStyle())
                .ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Hide window (plugin keeps running)"))))
                .OnClicked_Lambda([Close=Args._Close](){Close();return FReply::Handled();})[Caption(TEXT("X"))]];
            ChildSlot[SNew(SBorder).BorderImage(&Retail->Frame).Padding(IsBar?0:3)
                [SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(IsBar?18:ACELedger::ChromeHeaderHeight())
                    .Tag(Args._CompactWhenLocked?FName(TEXT("LedgerHeader")):FName(NAME_None))
                    .Visibility_Lambda([Lock=Locked]{return Lock.Get(false)?EVisibility::Collapsed:EVisibility::Visible;})
                    [SNew(SBorder).Tag(IsBar?TEXT("PluginBarHandle"):TEXT("PluginWindowHandle")).BorderImage(&Retail->TitleBackground)
                    .Padding(IsBar?0:3)
                    .ToolTip(FACEPluginStyle::Tooltip(TAttribute<FText>::CreateLambda([this](){return FText::FromString(CanManipulate&&!CanManipulate()?TEXT("Unlock the UI or hold Quick-show pinned windows to move"):TEXT("Drag to move"));})))
                    .Cursor_Lambda([this](){return CanManipulate&&!CanManipulate()?EMouseCursor::Default:EMouseCursor::CardinalCross;})
                    .OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent& E)
                    {
                        if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
                        if(!Move||(CanManipulate&&!CanManipulate()))return FReply::Handled();
                        Dragging=true;return FReply::Handled().CaptureMouse(SharedThis(this));
                    })[Title]]]
                +SVerticalBox::Slot().FillHeight(1)[SNew(SBox).Padding(0,IsBar?0:3)
                    .Tag(Args._CompactWhenLocked?FName(TEXT("LedgerContent")):FName(NAME_None))
                    .Visibility_Lambda([Mini=Args._Minimized](){return Mini.Get(false)?EVisibility::Collapsed:EVisibility::Visible;})[Args._Content.Widget]]
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[MakeResizeGrip()]]];
        }
        void ConstructBar(const FArguments& Args)
        {
            auto Header=SNew(SBorder).Tag(TEXT("PluginBarHandle"))
                .BorderImage(FCoreStyle::Get().GetBrush("NoBrush")).Padding(FMargin(3,1))
                .ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Drag to move. Right-click for layout, transparency and ordering. Hold Quick-show to edit the bar."))))
                .Cursor_Lambda([this]{return CanManipulate&&!CanManipulate()?EMouseCursor::Default:EMouseCursor::CardinalCross;})
                .OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent& E){return BeginDrag(E);})
                [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,3,0)
                    [SNew(SBox).HAlign(HAlign_Left)[SNew(SBox).WidthOverride(10).HeightOverride(2)
                        [SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(FLinearColor(.55f,.40f,.20f))]]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [SNew(SBox).WidthOverride(14).HeightOverride(14)
                        [SNew(SACEPluginButton).Cursor(EMouseCursor::Default).Tag(TEXT("PluginBarMinimize")).ButtonStyle(&TitleControlStyle())
                            .ContentPadding(FMargin(0)).HAlign(HAlign_Center).VAlign(VAlign_Center).IsFocusable(false)
                            .ToolTip(FACEPluginStyle::Tooltip(TAttribute<FText>::CreateLambda([Mini=Args._Minimized]{return FText::FromString(Mini.Get()?TEXT("Expand plugin bar"):TEXT("Minimize plugin bar"));})))
                            .OnClicked_Lambda([Toggle=Args._ToggleMinimized]{Toggle();return FReply::Handled();})
                            [SNew(SACEPluginText).Font(FCoreStyle::GetDefaultFontStyle("Regular",10)).ColorAndOpacity(FACEPluginStyle::Cream())
                                .Text_Lambda([Mini=Args._Minimized]{return FText::FromString(Mini.Get()?TEXT("+"):TEXT("-"));})]]]];
            ChildSlot[SNew(SOverlay)
                +SOverlay::Slot()[SNew(SCodexChrome).Tag(TEXT("PluginBarCodexChrome")).Style(Retail).Flat(true).HeaderHidden(true)]
                +SOverlay::Slot()[SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(ACEPluginBarLayout::Header)
                        .Visibility_Lambda([H=Host,Mini=Args._Minimized]{return Mini.Get(false)||(H.IsValid()&&H->IsPluginQuickShow())?EVisibility::Visible:EVisibility::Collapsed;})[Header]]
                    +SVerticalBox::Slot().FillHeight(1)
                        [SNew(SBox).Padding(ACEPluginBarLayout::Padding)
                            .Visibility_Lambda([Mini=Args._Minimized]{return Mini.Get(false)?EVisibility::Collapsed:EVisibility::Visible;})[Args._Content.Widget]]]
                +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
                    [SNew(SBorder).Tag(TEXT("PluginBarResize")).BorderImage(FCoreStyle::Get().GetBrush("NoBrush")).Padding(0)
                        .Visibility_Lambda([H=Host,Mini=Args._Minimized]{return H.IsValid()&&H->IsPluginQuickShow()&&!Mini.Get(false)?EVisibility::Visible:EVisibility::Collapsed;})
                        .ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Drag to arrange icons into rows and columns")))).Cursor(EMouseCursor::ResizeSouthEast)
                        .OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent& E)
                        {if(E.GetEffectingButton()!=EKeys::LeftMouseButton||(CanManipulate&&!CanManipulate()))return FReply::Unhandled();Resizing=true;return FReply::Handled().CaptureMouse(SharedThis(this));})
                        [SNew(SACELobbyGlyph).Kind(SACELobbyGlyph::EKind::Grip).Size(10.f).Color(FACEPluginStyle::Gold(.9f))]]];
        }
        FReply BeginDrag(const FPointerEvent& E)
        {
            if(E.GetEffectingButton()==EKeys::RightMouseButton&&ContextMenu)return ContextMenu(GetCachedGeometry(),E);
            if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
            if(!Move||(CanManipulate&&!CanManipulate()))return FReply::Handled();
            Dragging=true;return FReply::Handled().CaptureMouse(SharedThis(this));
        }
        static const FButtonStyle& TitleControlStyle()
        {
            static const FButtonStyle Style=[]
            {
                FButtonStyle S=FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
                S.SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource())
                    .SetDisabled(FSlateNoResource())
                    .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));return S;
            }();return Style;
        }
        void ConstructCodex(const FArguments& Args)
        {
            auto Glyph=[](SACELobbyGlyph::EKind Kind){return SNew(SACELobbyGlyph).Kind(Kind).Size(22.f).Color(FLinearColor(1.f,.96f,.82f));};
            // The plaque's left piece carries the silver ring; the fancy gold title starts just after it,
            // with the caps subtitle on the same line.
            auto Title=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(Id==TEXT("ucmmicro")?24.f:FMath::RoundToFloat(56*FACEPluginStyle::HeaderHeight()/42.)).HAlign(HAlign_Center)
                    [SNew(SBox).WidthOverride(24).HeightOverride(24).Tag(TEXT("PluginFrameIcon"))
                        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[Args._Icon.IsValid()?Args._Icon.ToSharedRef():SNullWidget::NullWidget]]]]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,0,0)[SNew(SACEPluginText).Visibility_Lambda([this](){return Id==TEXT("ucmmicro")&&GetCachedGeometry().GetLocalSize().X<240?EVisibility::Hidden:EVisibility::Visible;}).OverflowPolicy(ETextOverflowPolicy::Ellipsis).Text_Lambda([T=Args._Title]{return FText::FromString(T.Get());})
                    .Font(FCoreStyle::GetDefaultFontStyle("Fancy",18)).ColorAndOpacity(FACEPluginStyle::Gold())]
                // Always present so the title buttons stay right-aligned even without a subtitle.
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Id==TEXT("ucmmicro")?FMargin(0):FMargin(10,0,6,0))[SNew(SBox)[SNew(SACEPluginText).Text_Lambda([T=Args._Subtitle]{return FText::FromString(T.Get().ToUpper());})
                    .Visibility_Lambda([this,T=Args._Subtitle]{return Id==TEXT("ucmmicro")||T.Get().IsEmpty()||GetCachedGeometry().GetLocalSize().X<480?EVisibility::Collapsed:EVisibility::Visible;})
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular",9)).ColorAndOpacity(FACEPluginStyle::Muted())]];
            if(Host.IsValid())Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0)
                [SNew(SBox).WidthOverride(28).HeightOverride(30)[SNew(SACEPluginButton).Cursor(EMouseCursor::Default).Tag(TEXT("PluginFrameSettings"))
                    .ContentPadding(FMargin(1)).ButtonStyle(&TitleControlStyle()).IsFocusable(false)
                    .ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Plugin settings"))))
                    .OnClicked_Lambda([H=Host,Window=Id]{if(H.IsValid())H->OpenPluginSettings(Window);return FReply::Handled();})
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[DockIcon(TEXT("plugin.options"))]]]];
            if(Host.IsValid())Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0)
                [SNew(SBox).WidthOverride(28).HeightOverride(30)[SNew(SACEPluginButton).Cursor(EMouseCursor::Default).ContentPadding(FMargin(0)).Tag(TEXT("PluginFramePin"))
                .IsFocusable(false).ButtonStyle(&TitleControlStyle())
                .ToolTip(FACEPluginStyle::Tooltip(TAttribute<FText>::CreateLambda([H=Host,Window=Id]{return FText::FromString(H.IsValid()&&H->IsPluginWindowPinned(Window)?TEXT("Unpin"):TEXT("Pin and hide frame. Hold Quick-show pinned windows to move or unpin."));})))
                .OnClicked_Lambda([H=Host,Window=Id]{if(H.IsValid())H->SetPluginWindowPinned(Window,!H->IsPluginWindowPinned(Window));return FReply::Handled();})
                [Glyph(SACELobbyGlyph::EKind::Lock)]]];
            if(Args._Close)Title->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0)
                [SNew(SBox).WidthOverride(28).HeightOverride(30)[SNew(SACEPluginButton).Cursor(EMouseCursor::Default).ContentPadding(FMargin(0)).Tag(TEXT("PluginFrameClose")).IsFocusable(false).ButtonStyle(&TitleControlStyle())
                .ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Hide window (plugin keeps running)"))))
                .OnClicked_Lambda([Close=Args._Close](){Close();return FReply::Handled();})[Glyph(SACELobbyGlyph::EKind::Cross)]]];
            ChildSlot[SNew(SOverlay)
                +SOverlay::Slot()[SNew(SCodexChrome).Style(Retail).HeaderHidden(Locked)]
                +SOverlay::Slot()[SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(FACEPluginStyle::HeaderHeight())
                    .Tag(Args._CompactWhenLocked?FName(TEXT("LedgerHeader")):FName(NAME_None))
                    .Visibility_Lambda([Lock=Locked]{return Lock.Get(false)?EVisibility::Collapsed:EVisibility::Visible;})
                    [SNew(SBorder).Tag(TEXT("PluginWindowHandle")).BorderImage(FCoreStyle::Get().GetBrush("NoBrush")).Padding(FMargin(0,0,0,4))
                    .ToolTip(FACEPluginStyle::Tooltip(TAttribute<FText>::CreateLambda([this](){return FText::FromString(CanManipulate&&!CanManipulate()?TEXT("Unlock the UI or hold Quick-show pinned windows to move"):TEXT("Drag to move"));})))
                    .Cursor_Lambda([this](){return CanManipulate&&!CanManipulate()?EMouseCursor::Default:EMouseCursor::CardinalCross;})
                    .OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent& E){return BeginDrag(E);})[Title]]]
                +SVerticalBox::Slot().FillHeight(1)[SNew(SBox).Padding((Args._CompactWhenLocked||Id==TEXT("ucmmicro"))?FMargin(0,6,0,0):FMargin(8,6,8,0))
                    .Tag(Args._CompactWhenLocked?FName(TEXT("LedgerContent")):FName(NAME_None))[Args._Content.Widget]]
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBrush")).Padding(FMargin(8,2,4,4))
                    .Visibility_Lambda([this]{return Resize&&(!CanManipulate||CanManipulate())?EVisibility::Visible:EVisibility::Collapsed;})
                    .ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Drag to resize")))).Cursor(EMouseCursor::ResizeSouthEast)
                    .OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent& E){if(E.GetEffectingButton()!=EKeys::LeftMouseButton||(CanManipulate&&!CanManipulate()))return FReply::Unhandled();Resizing=true;return FReply::Handled().CaptureMouse(SharedThis(this));})
                    [SNew(SACELobbyGlyph).Kind(SACELobbyGlyph::EKind::Grip).Size(10.f).Color(FACEPluginStyle::Gold(.7f))]]]];
        }
        virtual void Tick(const FGeometry& G,double Time,float Delta) override
        {
            SCompoundWidget::Tick(G,Time,Delta);
            if(!Host.IsValid())return;
            bool ArtworkChanged=false;
            if(!ArtworkReady){Retail->Refresh();ArtworkChanged=ArtworkReady=Retail->HasDatArtwork();}
            const float Opacity=Host->GetPluginWindowOpacity(Id);
            const bool Hide=Host->IsPluginWindowChromeHidden(Id);
            if(!ArtworkChanged&&LastOpacity==Opacity&&LastHidden==Hide)return;
            LastOpacity=Opacity;LastHidden=Hide;Retail->SetWindowAppearance(Opacity,Hide);
            // Brush updates repaint the existing tree, preserving menus, focus and scroll.
            TFunction<void(SWidget&)> Repaint=[&](SWidget& W){W.Invalidate(ArtworkChanged?EInvalidateWidgetReason::Layout|EInvalidateWidgetReason::Paint:EInvalidateWidgetReason::Paint);
                if(auto* Children=W.GetChildren())for(int32 I=0;I<Children->Num();++I)Repaint(Children->GetChildAt(I).Get());};
            Repaint(*this);
        }
        virtual FReply OnPreviewMouseButtonDown(const FGeometry&,const FPointerEvent& E) override
        {
            if(Raise)Raise();
            return FReply::Unhandled();
        }
        virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E) override
        {
            if(!Frameless||E.GetEffectingButton()!=EKeys::LeftMouseButton||(CanManipulate&&!CanManipulate()))return FReply::Unhandled();
            const auto At=G.AbsoluteToLocal(E.GetScreenSpacePosition());
            Resizing=Resize&&At.X>=G.GetLocalSize().X-24&&At.Y>=G.GetLocalSize().Y-24;
            if(!Resizing&&!Move)return FReply::Unhandled();
            Dragging=!Resizing;return FReply::Handled().CaptureMouse(SharedThis(this));
        }
        virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override
        {
            if((!Dragging&&!Resizing)||!HasMouseCapture())return FReply::Unhandled();
            auto& Action=Resizing?Resize:Move;
            if(CanManipulate&&!CanManipulate())
            {Action(FVector2D::ZeroVector,true);Dragging=Resizing=false;return FReply::Handled().ReleaseMouseCapture();}
            Action(G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.AbsoluteToLocal(E.GetLastScreenSpacePosition()),false);
            return FReply::Handled();
        }
        virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E) override
        {
            if((!Dragging&&!Resizing)||E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
            auto& Action=Resizing?Resize:Move;Action(FVector2D::ZeroVector,true);Dragging=Resizing=false;return FReply::Handled().ReleaseMouseCapture();
        }
        virtual void OnMouseCaptureLost(const FCaptureLostEvent& E) override
        { if(Dragging)Move(FVector2D::ZeroVector,true);if(Resizing&&Resize)Resize(FVector2D::ZeroVector,true);Dragging=Resizing=false;SCompoundWidget::OnMouseCaptureLost(E); }
    private:
        TSharedRef<SWidget> MakeResizeGrip()
        {
            return SNew(SBorder).Tag(TEXT("PluginResizeGrip")).Padding(Frameless?FMargin(5,2):FMargin(12,2))
                .Visibility_Lambda([this]{return Resize&&(!CanManipulate||CanManipulate())?EVisibility::Visible:EVisibility::Collapsed;})
                .ToolTip(FACEPluginStyle::Tooltip(FText::FromString(TEXT("Drag to resize")))).Cursor(EMouseCursor::ResizeSouthEast)
                .OnMouseButtonDown_Lambda([this](const FGeometry&,const FPointerEvent& E)
                {
                    if(E.GetEffectingButton()!=EKeys::LeftMouseButton||!Resize||(CanManipulate&&!CanManipulate()))return FReply::Unhandled();
                    Resizing=true;return FReply::Handled().CaptureMouse(SharedThis(this));
                })[Caption(TEXT("◢"))];
        }
        TSharedPtr<FACEPluginStyle> Retail;
        TWeakObjectPtr<UACEPluginSubsystem> Host;FString Id;
        float LastOpacity=-1;bool LastHidden=false;
        bool ArtworkReady=false;
        bool Dragging=false,Resizing=false,Frameless=false;
        TFunction<void(FVector2D,bool)> Move,Resize;
        TFunction<void()> Raise;
        TAttribute<bool> Locked;
        TFunction<bool()> CanManipulate;
        TFunction<FReply(const FGeometry&,const FPointerEvent&)> ContextMenu;
    };
}

TSharedRef<SWidget> UACEPluginSubsystem::MakeWaypointArrowPreview()
{
    // The embedded preview also provides a resize corner on clients with a fixed HUD panel.
    const TWeakObjectPtr<UACEPluginSubsystem> H(this);
    return SNew(SBox).Tag(TEXT("Waypoint.ArrowPreview"))
        .Visibility_Lambda([H]{return H.IsValid()&&H->ShouldShowWaypointArrow()?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed;})
        .WidthOverride_Lambda([H]{return WaypointArrowFrameSize.X*(H.IsValid()?H->WaypointArrowScale():1.f);})
        .HeightOverride_Lambda([H]{return WaypointArrowFrameSize.Y*(H.IsValid()?H->WaypointArrowScale():1.f);})
        [SNew(SPluginFrame).Frameless(true).WindowId(TEXT("waypoint.arrow"))
            .Resize([H](FVector2D Delta,bool Save){if(H.IsValid())ResizeWaypointArrow(*H.Get(),Delta,Save);})
            [MakeWaypointPanel(false,true)]];
}

void SACEPluginDesktop::Construct(const FArguments& Args)
{
    Host=Args._Host;ManagerOnly=Args._ManagerOnly;FACEPluginStyle::Use(Args._Host);
    ConstrainWindows=ACERuntimeOptions::Get(TEXT("ConstrainUIWindows"))>.5f;
    SetVisibility(EVisibility::SelfHitTestInvisible);
    SetClipping(EWidgetClipping::ClipToBounds);
    ChildSlot[SAssignNew(Canvas,SConstraintCanvas)];
    if(ManagerOnly){Toggle(TEXT("__manager"));return;}
    FWindow Bar;
    Bar.Position=Host->GetPluginWindowPosition(BarId,FVector2D(8,80));Bar.Size=FVector2D(38,120);Bar.PluginBar=true;
    Bar.Widget=SNew(SPluginFrame).Host(Host.Get()).WindowId(BarId)
        .Minimized_Lambda([H=Host](){return H.IsValid()&&H->IsPluginBarMinimized();})
        .ToggleMinimized([H=Host](){if(H.IsValid())H->SetPluginBarMinimized(!H->IsPluginBarMinimized());})
        .CanManipulate([H=Host](){return H.IsValid()&&H->IsPluginQuickShow()&&H->CanManipulatePluginWindow(BarId);})
        .ContextMenu([this](const FGeometry&,const FPointerEvent& E){return ShowBarMenu(Windows.FindChecked(BarId).Widget.ToSharedRef(),E);})
        .Resize([this](FVector2D D,bool Save){Resize(BarId,D,Save);})
        .Move([this](FVector2D D,bool Save){Move(BarId,D,Save);})
        .Raise([this](){Raise(BarId);})
        [SAssignNew(Buttons,SUniformGridPanel).Tag(TEXT("PluginBarGrid"))];
    Canvas->AddSlot().Expose(Bar.Slot).Alignment(FVector2D::ZeroVector).ZOrder(10000)[Bar.Widget.ToSharedRef()];
    Windows.Add(BarId,Bar);
    Refresh();
}
FVector2D SACEPluginDesktop::DisplaySize(const FWindow& W) const
{
    if(Host.IsValid())
    {
        if(!W.LedgerId.IsEmpty())
        {
            auto Size=Host->LedgerSize(W.LedgerId);
            Size.X=FMath::Max(W.Size.X,W.LedgerId==TEXT("supplyledger")?88.:160.);
            if(W.Size.Y>0)
            {
                const double SavedHeight=W.Size.Y+Host->LedgerChromeHeight(W.LedgerId,Host->IsPluginWindowChromeHidden(W.LedgerId));
                Size.Y=SavedHeight;
            }
            return Size;
        }
        if(W.PluginBar&&Host->IsPluginBarMinimized())return FVector2D(Host->IsPluginBarHorizontal()?70:38,18);
        if(W.MapOverlay&&Host->WaypointOption(TEXT("map_minimized"),false))return FVector2D(70,26);
        if(W.Id==TEXT("waypoint.arrow"))return W.Size*Host->WaypointArrowScale();
    }
    auto Size=W.Size;
    if(W.PluginBar&&Host.IsValid()&&!Host->IsPluginQuickShow())Size.Y-=ACEPluginBarLayout::Header;
    if(W.Id==TEXT("thirdeye")&&Host.IsValid())
        for(const auto& P:Host->Plugins)if(P->Id==W.Id&&P->PanelSize.Y>0)
            Size.Y=FMath::Max(Size.Y,P->PanelSize.Y+ACELedger::ChromeHeaderHeight());
    if(W.Id==TEXT("ucmmicro"))Size.X=FMath::Max(160.,Size.X);
    if(W.Id==TEXT("ucmmicro")&&Size.X<312&&Host.IsValid()&&Host->LedgerOption(TEXT("ucmmicro"),TEXT("condensed")))
        Size.Y=FMath::Max(250.,Size.Y*.5);
    if(W.Id==TEXT("actiondeck")&&Host.IsValid())
    {
        const auto* Deck=Host->GetGameInstance()->GetSubsystem<UACEActionDeckSubsystem>();
        const bool Hidden=Host->IsPluginWindowChromeHidden(W.Id);
        // Square rows, toolbar, frame padding and the resize grip.
        // Only an active macro adds the status footer.
        // The grip is outside the content area and must not cover the last row.
        Size.Y=(Size.X-6)*Deck->VisibleRows()/UACEActionDeckSubsystem::Columns+68+(Host->CanManipulatePluginWindow(W.Id)?24:0)
            +(Deck->IsConfigOpen()?300:0)-(Hidden?ACEActionDeckLayout::ToolbarHeight:0)
            +(Deck->IsMacroRunning()?ACEActionDeckLayout::StatusHeight:0);
    }
    if(!W.PluginBar&&!W.MapOverlay&&W.Id!=TEXT("waypoint.arrow")&&Host.IsValid()&&Host->IsPluginWindowChromeHidden(W.Id))
        Size.Y=FMath::Max(1.,Size.Y-ACELedger::ChromeHeaderHeight());
    return Size;
}
void SACEPluginDesktop::Layout(FWindow& W)
{
    const FVector2D Display=DisplaySize(W);
    const bool HiddenHeader=!W.PluginBar&&!W.MapOverlay&&W.Id!=TEXT("waypoint.arrow")&&Host.IsValid()&&Host->IsPluginWindowChromeHidden(W.Id);
    const bool LockedLedger=HiddenHeader&&!W.LedgerId.IsEmpty();
    const double HeaderOffset=W.PluginBar&&Host.IsValid()&&!Host->IsPluginQuickShow()&&!Host->IsPluginBarMinimized()?ACEPluginBarLayout::Header:
        HiddenHeader?ACELedger::ChromeHeaderHeight()+(W.Id==TEXT("actiondeck")?ACEActionDeckLayout::ToolbarHeight:0):0.;
    // Saved placement describes the expanded window. Remove the header above
    // the content, and clamp against that same footprint in both lock states.
    // Otherwise both collapsing the header and bottom-edge clamping move rows.
    FVector2D Expanded=Display;
    if(LockedLedger)Expanded.Y+=Host->LedgerChromeHeight(W.LedgerId,false)-Host->LedgerChromeHeight(W.LedgerId,true);
    else if(HiddenHeader||W.PluginBar)Expanded.Y+=HeaderOffset;
    if(!ConstrainWindows||ViewSize.X<=0||ViewSize.Y<=0)
    {W.Slot->SetOffset(FMargin(W.Position.X,W.Position.Y+HeaderOffset,Display.X,Display.Y));return;}
    const FVector2D Size(FMath::Min(Display.X,ViewSize.X),FMath::Min(Display.Y,FMath::Max(0.,ViewSize.Y-HeaderOffset)));
    // Fit the rendered window without overwriting the user's saved placement
    // during login, minimization or a temporary viewport size change.
    const FVector2D At(FMath::Clamp(W.Position.X,0.,FMath::Max(0.,ViewSize.X-Size.X)),
        FMath::Clamp(W.Position.Y,0.,FMath::Max(0.,ViewSize.Y-Expanded.Y))+HeaderOffset);
    W.Slot->SetOffset(FMargin(At.X,At.Y,Size.X,Size.Y));
}
void SACEPluginDesktop::Tick(const FGeometry& G,double Time,float Delta)
{
    SCompoundWidget::Tick(G,Time,Delta);
    const bool Constrain=ACERuntimeOptions::Get(TEXT("ConstrainUIWindows"))>.5f;
    const bool BoundsChanged=Constrain!=ConstrainWindows||!G.GetLocalSize().Equals(ViewSize);
    ConstrainWindows=Constrain;ViewSize=G.GetLocalSize();
    if(BoundsChanged&&!ManagerOnly)Refresh();
    if(auto* Arrow=Windows.Find(TEXT("waypoint.arrow"));Arrow&&Arrow->Open&&Host.IsValid())
        Arrow->Widget->SetVisibility(Host->IsWaypointUnlocked()?EVisibility::Visible:EVisibility::HitTestInvisible);

    if(auto* Map=Windows.Find(TEXT("waypoint.dungeon"));Map&&Map->Open&&Host.IsValid())
    {
        const auto P=Host->WaypointPlayerPosition();
        Map->Widget->SetVisibility(!P.IsValid()?EVisibility::Collapsed:EVisibility::Visible);
        Layout(*Map); // Minimize without replacing the saved expanded size.
    }
    for(auto& Pair:Windows)
    {
        const bool Hidden=Host.IsValid()&&Host->IsPluginWindowChromeHidden(Pair.Key);
        if(BoundsChanged||Hidden!=Pair.Value.HiddenChrome||!Pair.Value.LedgerId.IsEmpty()||Pair.Key==TEXT("actiondeck")||Pair.Key==TEXT("thirdeye")||Pair.Key==TEXT("ucmmicro")
            ||(Pair.Value.Open&&Pair.Key==TEXT("waypoint.arrow")))Layout(Pair.Value);
        Pair.Value.HiddenChrome=Hidden;
    }
}
void SACEPluginDesktop::Move(const FString& Id,FVector2D Delta,bool Save)
{
    if(auto* W=Windows.Find(Id))
    {
        if(!Delta.IsNearlyZero()&&(!Host.IsValid()||!Host->CanManipulatePluginWindow(Id)))return;
        if(!Delta.IsNearlyZero())
        {
            const auto Offset=W->Slot->GetOffset();W->Position=FVector2D(Offset.Left,Offset.Top)+Delta;
            if(W->PluginBar&&!Host->IsPluginQuickShow()&&!Host->IsPluginBarMinimized())W->Position.Y-=ACEPluginBarLayout::Header;
            if(ConstrainWindows&&ViewSize.X>0&&ViewSize.Y>0)
            {const FVector2D Size=DisplaySize(*W);W->Position.X=FMath::Clamp(W->Position.X,0.,FMath::Max(0.,ViewSize.X-Size.X));W->Position.Y=FMath::Clamp(W->Position.Y,0.,FMath::Max(0.,ViewSize.Y-Size.Y));}
        }
        Layout(*W);if(Save&&Host.IsValid())Host->SavePluginWindowPosition(Id,W->Position);
    }
}
void SACEPluginDesktop::SaveOverlayLayout()
{
    if(!Host.IsValid())return;
    // A logout during a drag must save every plugin, including third-party UI.
    for(const auto& Pair:Windows)
    {
        Host->SavePluginWindowPosition(Pair.Key,Pair.Value.Position);
        if(!Pair.Value.PluginBar&&Pair.Key!=TEXT("waypoint.arrow"))Host->SavePluginWindowPosition(SizeKey(Pair.Key),Pair.Value.Size);
    }
}
void SACEPluginDesktop::Resize(const FString& Id,FVector2D Delta,bool Save)
{
    if(!Delta.IsNearlyZero()&&(!Host.IsValid()||!Host->CanManipulatePluginWindow(Id)))return;
    if(auto* W=Windows.Find(Id))
    {
     if(W->PluginBar)
     {
         if(Host->IsPluginBarMinimized())return;
         const int32 Count=Buttons->GetChildren()->Num();
         const auto Pitch=ACEPluginBarLayout::Pitch(ACEPluginBarLayout::Tile(Host->IsPluginBarLarge(),Host->ArePluginBarLabelsVisible(),Host->IsPluginBarHorizontal(),ACERuntimeOptions::PluginTextScale()),Host->IsPluginBarLarge());
         if(BarResizeExtent.IsNearlyZero())BarResizeExtent=W->Size;
         BarResizeExtent+=Delta;BarResizeDelta+=Delta;
         BarResizeExtent.X=FMath::Clamp(BarResizeExtent.X,8.+Pitch.X,8.+Pitch.X*FMath::Max(1,Count));
         BarResizeExtent.Y=FMath::Clamp(BarResizeExtent.Y,26.+Pitch.Y,26.+Pitch.Y*FMath::Max(1,Count));
         const bool ByRows=FMath::Abs(BarResizeDelta.Y)/Pitch.Y>FMath::Abs(BarResizeDelta.X)/Pitch.X;
         const int32 Columns=ACEPluginBarLayout::ResizeColumns(Count,BarResizeExtent,Pitch,ByRows);
         Host->SetPluginBarColumns(Columns,Save);
         if(Save){BarResizeExtent=BarResizeDelta=FVector2D::ZeroVector;}
         return;
     }
     if(Id==TEXT("waypoint.arrow"))
     {
         if(Host.IsValid()){ResizeWaypointArrow(*Host.Get(),Delta,Save);Layout(*W);}
         return;
     }
     if(UACEPluginSubsystem::IsLedger(Id))
     {
         // Persist the list area; pinning only hides the editor chrome.
         const double Chrome=Host->LedgerChromeHeight(Id,Host->IsPluginWindowChromeHidden(Id));
         const FVector2D Size=DisplaySize(*W)+Delta;
         const double MinWidth=Id==TEXT("supplyledger")?88.:160.;
         W->Size=FVector2D(FMath::Clamp(Size.X,MinWidth,FMath::Max(MinWidth,ViewSize.X)),
             FMath::Clamp(Size.Y-Chrome,40.,FMath::Max(40.,ViewSize.Y-Chrome)));
         Layout(*W);if(Save)Host->SavePluginWindowPosition(SizeKey(Id),W->Size);return;
     }
     if(Id==TEXT("ucmmicro")&&W->Size.X<312&&Host.IsValid()&&Host->LedgerOption(Id,TEXT("condensed"))&&!FMath::IsNearlyZero(Delta.Y))
         Delta.Y=2*(FMath::Max(250.,W->Size.Y*.5)+Delta.Y)-W->Size.Y;
     if(Id==TEXT("thirdeye"))W->Size=DisplaySize(*W);
     W->Size+=Delta;const double MinWidth=Id==TEXT("actiondeck")?360.:Id==TEXT("itemtools")?380.:Id==TEXT("ucmmicro")?160.:Id==TEXT("waypoint.route")?280.:96.,MinHeight=Id==TEXT("waypoint.route")?180.:64.;W->Size.X=FMath::Clamp(W->Size.X,MinWidth,FMath::Max(MinWidth,ViewSize.X));W->Size.Y=FMath::Clamp(W->Size.Y,MinHeight,FMath::Max(MinHeight,ViewSize.Y));Layout(*W);
     if(Save&&Host.IsValid())Host->SavePluginWindowPosition(PanelSizeKey(Id),W->Size);}
}
void SACEPluginDesktop::Raise(const FString& Id)
{if(Id!=BarId)if(auto* W=Windows.Find(Id))W->Slot->SetZOrder(++TopOrder);}
FString SACEPluginDesktop::ResolveWindowId(const FString& Id) const
{
    // NAV and Map are entry views of the same interactive Waypoint interface.
    // Keep the first frame and its current page, input and layout. The pinned
    // minimap and direction arrow remain separate HUD readouts.
    if(Id==TEXT("waypoint")||Id==TEXT("waypoint.map"))
        for(const TCHAR* Existing:{TEXT("waypoint"),TEXT("waypoint.map")})
            if(Windows.Contains(Existing))return Existing;
    return Id;
}
bool SACEPluginDesktop::IsOpen(const FString& Id) const
{const auto* W=Windows.Find(ResolveWindowId(Id));return W&&W->Open;}
bool SACEPluginDesktop::ContainsPoint(const FString& Id,FVector2D Absolute) const
{
    const auto* W=Windows.Find(ResolveWindowId(Id));
    return W&&W->Open&&W->Widget&&W->Widget->GetCachedGeometry().IsUnderLocation(Absolute);
}
void SACEPluginDesktop::Hide(const FString& Id,bool Remember)
{
    if(auto* W=Windows.Find(Id))
    {
        const bool Focused=W->Widget->HasKeyboardFocus()||W->Widget->HasFocusedDescendants();
        if(Host.IsValid()&&Remember)
        {
            if(Id==TEXT("waypoint.arrow"))Host->SetWaypointOption(TEXT("arrow"),false);
            else Host->SavePluginWindowVisibility(Id,false);
        }
        W->Open=false;W->Widget->SetVisibility(EVisibility::Collapsed);
        if(Focused)FSlateApplication::Get().SetAllUserFocusToGameViewport();
    }
}
void SACEPluginDesktop::Toggle(const FString& RequestedId)
{
    const FString Id=ResolveWindowId(RequestedId);
    if(IsOpen(Id))Hide(Id);
    else Open(Id);
}
bool SACEPluginDesktop::Open(const FString& RequestedId)
{
    if(!Host.IsValid())return false;
    const FString Id=ResolveWindowId(RequestedId);
    const bool Manager=Id==TEXT("__manager");
    TSharedPtr<FACEClientPlugin> Plugin;
    for(auto P:Host->Plugins)if((P->Id==Id || (Id.StartsWith(TEXT("waypoint."))&&P->Id==TEXT("waypoint")) || (Id==TEXT("ucm.log")&&(P->Id==TEXT("ucm")||P->UsesCompactControls())))&&(P->Enabled||Id==TEXT("ucm.log")))Plugin=P;
    if(!Plugin&&!Manager&&!(Id==TEXT("waypoint.arrow")&&Host->ShouldShowWaypointArrow()))return false;
    if(Id==TEXT("waypoint.route")&&Host->WaypointItinerary.IsEmpty())return false;
    FACEPluginStyle::Use(Host.Get());
    const bool Arrow=Id==TEXT("waypoint.arrow");
    if(Arrow&&!Host->ShouldShowWaypointArrow())return false;
    TAttribute<EVisibility> OpenVisibility(EVisibility::Visible);
    if(Arrow)OpenVisibility.BindLambda([H=Host]()
    {
        if(!H.IsValid()||!H->ShouldShowWaypointArrow())return EVisibility::Collapsed;
        return H->IsWaypointUnlocked()?EVisibility::Visible:EVisibility::HitTestInvisible;
    });
    if(auto* W=Windows.Find(Id))
    {
        Host->SavePluginWindowVisibility(Id,true);W->Open=true;W->Widget->SetVisibility(OpenVisibility);
        Layout(*W);Raise(Id);return true;
    }
    FWindow W;W.Id=Id;W.Position=Host->GetPluginWindowPosition(Id,FVector2D(84+24*(Windows.Num()-1),80+24*(Windows.Num()-1)));W.Size=Host->GetPluginWindowPosition(PanelSizeKey(Id),FVector2D(780,700));
    if(Id==TEXT("wiki"))W.Size=Host->GetPluginWindowPosition(PanelSizeKey(Id),FVector2D(520,540));
    if(Id==TEXT("treestats"))W.Size=Host->GetPluginWindowPosition(PanelSizeKey(Id),FVector2D(460,330));
    const bool Dungeon=Id==TEXT("waypoint.dungeon");
    W.MapOverlay=Dungeon;
    const bool Ledger=UACEPluginSubsystem::IsLedger(Id);
    if(Ledger){W.LedgerId=Id;W.Size=Host->GetPluginWindowPosition(SizeKey(Id),FVector2D(Id==TEXT("supplyledger")?200:290,0));}
    if(Id==TEXT("looteditor"))W.Size=Host->GetPluginWindowPosition(TEXT("looteditor.compact_size"),FVector2D(720,560));
    if(Id==TEXT("itemtools"))W.Size=Host->GetPluginWindowPosition(TEXT("itemtools.compact_size"),FVector2D(480,380));
    if(Id==TEXT("ucmmicro"))W.Size=Host->GetPluginWindowPosition(PanelSizeKey(Id),FVector2D(360,340));
    if(Id==TEXT("autocraft"))W.Size=Host->GetPluginWindowPosition(PanelSizeKey(Id),FVector2D(520,460));
    if(Id==TEXT("looteditor"))W.Size=Host->GetPluginWindowPosition(TEXT("looteditor.simple_size"),FVector2D(660,480));
    if(Id==TEXT("thirdeye"))W.Size=Host->GetPluginWindowPosition(TEXT("thirdeye.slim_size"),FVector2D(320,100));
    if(Id==TEXT("actiondeck"))W.Size=Host->GetPluginWindowPosition(Id+TEXT(".size"),FVector2D(530,203));
    if(Id==TEXT("ucm.log"))W.Size=Host->GetPluginWindowPosition(PanelSizeKey(Id),FVector2D(620,360));
    if(Id==TEXT("waypoint.route"))W.Size=Host->GetPluginWindowPosition(PanelSizeKey(Id),FVector2D(440,360));
    if(Manager)W.Size=Host->GetPluginWindowPosition(Id+TEXT(".size"),FACEPluginStyle::IsCodex()?FVector2D(880,640):FVector2D(740,600));
    if(Arrow)W.Size=WaypointArrowFrameSize;
    if(Dungeon)W.Size=Host->GetPluginWindowPosition(Id+TEXT(".size"),FVector2D(420,420));
    W.Widget=SNew(SPluginFrame).Host(Host.Get()).WindowId(Id).Title_Lambda([Id,Manager,Arrow,Plugin](){return Manager?TEXT("Plugin Manager"):Id==TEXT("ucm.log")?TEXT("UCM Log"):Arrow?TEXT("Waypoint · drag when unlocked"):Id==TEXT("waypoint.map")?TEXT("Waypoint Map"):Id==TEXT("waypoint.route")?TEXT("Waypoint Route"):Plugin->DisplayTitle();})
        .Frameless(Arrow||Dungeon)
        .Icon(WindowIcon(Host.Get(),Id))
        .Subtitle_Lambda([H=Host,Manager,Plugin,Ledger]()
        {
            if(Manager&&H.IsValid())return FString::Printf(TEXT("%d installed"),H->Plugins.Num());
            return Plugin&&!Ledger&&!Plugin->Version.IsEmpty()?TEXT("Version ")+Plugin->Version:FString();
        })
        .CompactWhenLocked(Ledger)
        .Locked_Lambda([H=Host,Id]{return H.IsValid()&&H->IsPluginWindowChromeHidden(Id);})
        .CanManipulate([H=Host,Id]{return H.IsValid()&&H->CanManipulatePluginWindow(Id);})
        .Move([this,Id](FVector2D D,bool Save){Move(Id,D,Save);})
        .Resize([this,Id](FVector2D D,bool Save){Resize(Id,D,Save);})
        .Raise([this,Id](){Raise(Id);}).Close([this,Id,Manager](){if(Manager&&ManagerOnly){Host->CloseDesktopPluginManager();return;}Hide(Id);})[Manager?Host->MakePanel():Dungeon?Host->MakeWaypointDungeonOverlay():Arrow?Host->MakeWaypointPanel(false,true):Host->MakePanel(Id)];
    if(Dungeon)W.Widget->SetVisibility(EVisibility::Collapsed); // Tick validates the current cell before showing it.
    if(Arrow)W.Widget->SetVisibility(OpenVisibility);
    Canvas->AddSlot().Expose(W.Slot).Alignment(FVector2D::ZeroVector).ZOrder(++TopOrder)[W.Widget.ToSharedRef()];Layout(W);Windows.Add(Id,W);
    Host->SavePluginWindowVisibility(Id,true);
    return true;
}
void SACEPluginDesktop::Refresh()
{
    if(!Host.IsValid()||ManagerOnly)return;
    FACEPluginStyle::Use(Host.Get());
    for(const auto& P:Host->Plugins)if(P->Enabled&&Host->WasPluginWindowOpen(P->Id)&&!Windows.Contains(ResolveWindowId(P->Id)))Open(P->Id);
    Windows.FindChecked(BarId).Widget->SetVisibility(Host->IsPluginBarVisible()?EVisibility::Visible:EVisibility::Collapsed);
    Layout(Windows.FindChecked(BarId));
    const bool Horizontal=Host->IsPluginBarHorizontal();
    const bool Labels=Host->ArePluginBarLabelsVisible();
    const bool Large=Host->IsPluginBarLarge();
    const float TilePadding=Large?3.f:2.f;
    const float TextScale=FMath::Max(1.f,ACERuntimeOptions::PluginTextScale());
    const FVector2D TileSize=ACEPluginBarLayout::Tile(Large,Labels,Horizontal,TextScale);
    FString Next=(Horizontal?FString(TEXT("horizontal|")):FString(TEXT("vertical|")))+FString::FromInt(Host->GetPluginOrderRevision())+TEXT("|");TSet<FString> Enabled;
    for(auto P:Host->Plugins)if(P->Enabled){Next+=P->Id+(Host->IsPluginOnBar(P->Id)?TEXT("|"):TEXT("~|"));Enabled.Add(P->Id);}
    Next+=FACEPluginStyle::ThemeName()+(Labels?TEXT("|labels|"):TEXT("|icons|"))
        +(Large?TEXT("large|"):TEXT("small|"))+FString::SanitizeFloat(TextScale)
        +FString::Printf(TEXT("|%d|%g|%g"),Host->GetPluginBarColumns(),ConstrainWindows?ViewSize.X:0.,ConstrainWindows?ViewSize.Y:0.);
    if(Host->Plugins.ContainsByPredicate([](const auto& P){return P->Id==TEXT("ucm")||P->UsesCompactControls();}))Enabled.Add(TEXT("ucm.log"));
    for(const TCHAR* Id:{TEXT("ucm.log"),TEXT("waypoint.map")})
        if((Enabled.Contains(Id)||(FString(Id)==TEXT("waypoint.map")&&Enabled.Contains(TEXT("waypoint"))))
            &&Host->WasPluginWindowOpen(Id)&&!Windows.Contains(ResolveWindowId(Id)))Open(Id);
    if(Enabled.Contains(TEXT("waypoint")))
    {
        Enabled.Add(TEXT("waypoint.map"));Enabled.Add(TEXT("waypoint.arrow"));Enabled.Add(TEXT("waypoint.dungeon"));Enabled.Add(TEXT("waypoint.route"));
        if(!Host->WaypointItinerary.IsEmpty()&&Host->WasPluginWindowOpen(TEXT("waypoint.route"))&&!Windows.Contains(TEXT("waypoint.route")))Open(TEXT("waypoint.route"));

        const bool Pin=Host->WaypointOption(TEXT("dungeon_overlay"));
        if(Pin&&!IsOpen(TEXT("waypoint.dungeon")))Toggle(TEXT("waypoint.dungeon"));
        else if(!Pin&&IsOpen(TEXT("waypoint.dungeon")))Hide(TEXT("waypoint.dungeon"));
    }
    if(Host->ShouldShowWaypointArrow())
    {
        Enabled.Add(TEXT("waypoint.arrow"));
        if(!IsOpen(TEXT("waypoint.arrow")))Open(TEXT("waypoint.arrow"));
    }
    else if(IsOpen(TEXT("waypoint.arrow")))Hide(TEXT("waypoint.arrow"),false);
    if(Next==Signature&&Buttons->GetChildren()->Num())return;
    Signature=Next;
    for(auto It=Windows.CreateIterator();It;++It)if(It.Key()!=BarId&&!Enabled.Contains(It.Key()))
    {Hide(It.Key(),false);Canvas->RemoveSlot(It.Value().Widget.ToSharedRef());It.RemoveCurrent();}
    Buttons->ClearChildren();
    Buttons->SetSlotPadding(FMargin(TilePadding));
    auto FindPlugin=[&](const FString& Id)->TSharedPtr<FACEClientPlugin>
    {for(const auto& P:Host->Plugins)if(P->Id==Id)return P;return nullptr;};
    TArray<FString> Visible;
    for(const auto& Id:Host->PluginDisplayOrder())
    {
        const auto P=FindPlugin(Id);
        if(Id!=TEXT("__manager")&&!(P&&P->Enabled)&&!(Id==TEXT("ucm.log")&&Enabled.Contains(TEXT("ucm")))
            &&!(Id==TEXT("waypoint.map")&&Enabled.Contains(TEXT("waypoint"))))continue;
        if(Id!=TEXT("__manager")&&!Host->IsPluginOnBar(Id.StartsWith(TEXT("waypoint."))?FString(TEXT("waypoint")):Id==TEXT("ucm.log")?FString(TEXT("ucm")):Id))continue;
        Visible.Add(Id);
    }
    const auto Grid=ACEPluginBarLayout::Fit(Visible.Num(),Host->GetPluginBarColumns()>0?Host->GetPluginBarColumns():Horizontal?Visible.Num():1,
        ACEPluginBarLayout::Pitch(TileSize,Large),ConstrainWindows?ViewSize:FVector2D::ZeroVector);
    BarColumns=Grid.Columns;
    for(const FString& Id:Visible)
    {
        const auto P=FindPlugin(Id);
        const bool Manager=Id==TEXT("__manager");
        const float IconSize=Large?(Labels?32.f:36.f):(Labels?24.f:26.f);
        auto Icon=SNew(SBox).Tag(FName(*(TEXT("PluginBarIcon.")+Id))).WidthOverride(IconSize).HeightOverride(IconSize)
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[WindowIcon(Host.Get(),Id)]];
        const auto Open=TAttribute<bool>::CreateLambda([this,Id,Manager]{return Manager?Host.IsValid()&&Host->IsManagerOpen():IsOpen(Id);});
        const auto Title=TAttribute<FText>::CreateLambda([P,Id,Manager]{return FText::FromString(Manager?TEXT("Plugins"):P?P->DisplayTitle():Id==TEXT("ucm.log")?TEXT("UCM Log"):TEXT("Map"));});
        TSharedRef<SWidget> Content=Icon;
        if(Labels)
        {
            auto Name=SNew(STextBlock).Tag(FName(*(TEXT("PluginBarLabel.")+Id))).Text(Title)
                .Font(FACEPluginStyle::ScaledFont(FCoreStyle::GetDefaultFontStyle("Bold",12)))
                .ColorAndOpacity(FLinearColor(FColor(244,248,255))).AutoWrapText(true)
                .Justification(Horizontal?ETextJustify::Center:ETextJustify::Left);
            if(Horizontal)Content=SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Icon]
                +SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center).Padding(0,3,0,0)[Name];
            else Content=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(10,0,0,0)[Name]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5,0,0,0)
                    [SNew(STextBlock).Text(FText::FromString(TEXT("OPEN"))).Font(FCoreStyle::GetDefaultFontStyle("Bold",10))
                        .ColorAndOpacity(FLinearColor::White).Visibility_Lambda([Open]{return Open.Get()?EVisibility::HitTestInvisible:EVisibility::Hidden;})];
        }
        auto Button=SNew(SPluginLauncherButton).ContentPadding(Large?FMargin(8,6):FMargin(5,4)).Tag(Manager?FName(TEXT("PluginOptions")):FName(*(TEXT("PluginBarButton.")+Id)))
                .HAlign(Labels?HAlign_Fill:HAlign_Center).VAlign(Labels?VAlign_Fill:VAlign_Center)
                .Cursor(EMouseCursor::Default).ButtonStyle(&SPluginLauncherButton::ClearStyle()).IsFocusable(false).AllowDragDrop(true)
                .OnSlateButtonDragDetected_Lambda([H=Host,Id](const FGeometry&,const FPointerEvent&){return ACEPluginOrder::BeginDrag(H.Get(),Id,BarId);})
                .ToolTip(FACEPluginStyle::Tooltip(TAttribute<FText>::CreateLambda([H=Host,P,Id,Manager]()
                {
                    FString Tip=Manager?TEXT("Plugin Manager"):P?P->DisplayTitle():Id==TEXT("ucm.log")?TEXT("UCM activity and problem log"):TEXT("Waypoint world / dungeon map");
                    if(P&&P->Id==TEXT("looteditor"))
                    {
                        bool Looting=false;for(const auto& Other:H->Plugins)if(Other->Id==TEXT("ucm"))Other->Profile->TryGetBoolField(TEXT("looting"),Looting);
                        Tip+=TEXT("\nClick to open/close the editor. This does not toggle looting.\nUCM looting: ")+FString(Looting?TEXT("enabled"):TEXT("disabled"));
                    }
                    else if(P)Tip+=TEXT("\nClick to show/hide\n")+P->Status;
                    return FText::FromString(Tip+TEXT("\nRight-click for bar layout, size, pin / unpin and settings.\nDrag to reorder while unlocked. Hold Quick-show if pinned."));
                })))
                .OnClicked_Lambda([this,Id,Manager](){if(Manager)Host->TogglePanel();else Toggle(Id);return FReply::Handled();})[Content];
        Button->SetIdentity(Id,Open,BarColumns>1,TAttribute<float>::CreateLambda([H=Host]{return H.IsValid()?H->GetPluginWindowOpacity(BarId):1.f;}));
        Button->SetContextMenu([this,Id,Weak=TWeakPtr<SWidget>(Button)](const FGeometry&,const FPointerEvent& E)
        {if(auto Owner=Weak.Pin())return ShowBarMenu(Owner.ToSharedRef(),E,Id);return FReply::Unhandled();});
        const int32 Index=Buttons->GetChildren()->Num();
        Buttons->AddSlot(Index%BarColumns,Index/BarColumns)
            [SNew(SACEPluginOrderTarget).Host(Host.Get()).Id(Id).LockId(BarId).Horizontal(BarColumns>1)
                .Tag(FName(*(TEXT("PluginBarOrder.")+Id)))
                [SNew(SBox).WidthOverride(TileSize.X).HeightOverride(TileSize.Y).Clipping(EWidgetClipping::ClipToBounds)[Button]]];
    }
    auto& Bar=Windows.FindChecked(BarId);
    Bar.Size=Grid.Size;
    Layout(Bar);
}

FReply SACEPluginDesktop::ShowBarMenu(TSharedRef<SWidget> Owner,const FPointerEvent& E,const FString& Id)
{
    if(!Host.IsValid())return FReply::Unhandled();
    const auto H=Host;
    FMenuBuilder Menu(true,nullptr);
    Menu.BeginSection(NAME_None,FText::FromString(TEXT("Plugin bar")));
    auto Preset=[&](const TCHAR* Name,bool Horizontal)
    {
        Menu.AddMenuEntry(FText::FromString(Name),FText::GetEmpty(),FSlateIcon(),
            FUIAction(FExecuteAction::CreateLambda([H,Horizontal]{if(H.IsValid())H->SetPluginBarHorizontal(Horizontal);})));
    };
    Preset(TEXT("Single row"),true);Preset(TEXT("Single column"),false);
    Menu.AddMenuEntry(FText::FromString(TEXT("Four columns")),FText::FromString(TEXT("Arrange sixteen icons as a 4 x 4 grid. Hold Quick-show and drag the resize corner for any other shape.")),FSlateIcon(),
        FUIAction(FExecuteAction::CreateLambda([H]{if(H.IsValid())H->SetPluginBarColumns(4);})));
    Menu.AddMenuEntry(FText::FromString(TEXT("Large plugin bar")),FText::GetEmpty(),FSlateIcon(),
        FUIAction(FExecuteAction::CreateLambda([H]{if(H.IsValid())H->SetPluginBarLarge(!H->IsPluginBarLarge());}),FCanExecuteAction(),
            FIsActionChecked::CreateLambda([H]{return H.IsValid()&&H->IsPluginBarLarge();})),NAME_None,EUserInterfaceActionType::ToggleButton);
    Menu.AddMenuEntry(FText::FromString(TEXT("Show plugin names")),FText::GetEmpty(),FSlateIcon(),
        FUIAction(FExecuteAction::CreateLambda([H]{if(H.IsValid())H->SetPluginBarLabelsVisible(!H->ArePluginBarLabelsVisible());}),FCanExecuteAction(),
            FIsActionChecked::CreateLambda([H]{return H.IsValid()&&H->ArePluginBarLabelsVisible();})),NAME_None,EUserInterfaceActionType::ToggleButton);
    Menu.AddWidget(SNew(SBox).WidthOverride(320).Padding(8)[H->MakePluginWindowControls(BarId)],FText::FromString(TEXT("Background transparency")),true);
    if(H->IsPluginBarMinimized())Menu.AddMenuEntry(FText::FromString(TEXT("Expand plugin bar")),FText::GetEmpty(),FSlateIcon(),
        FUIAction(FExecuteAction::CreateLambda([H]{if(H.IsValid())H->SetPluginBarMinimized(false);})));
    Menu.EndSection();
    if(!Id.IsEmpty())
    {
        // Use visible grid order so moving one position never disappears into a hidden plugin.
        TArray<FString> Order;
        for(int32 I=0;I<Buttons->GetChildren()->Num();++I)
            Order.Add(Buttons->GetChildren()->GetChildAt(I)->GetTag().ToString().RightChop(15)); // PluginBarOrder.
        const int32 Index=Order.IndexOfByKey(Id);
        auto MoveEntry=[&](const TCHAR* Label,int32 Target,bool After)
        {
            if(!Order.IsValidIndex(Target))return;
            Menu.AddMenuEntry(FText::FromString(Label),FText::FromString(TEXT("You can also hold Quick-show and drag icons into a new order.")),FSlateIcon(),
                FUIAction(FExecuteAction::CreateLambda([H,Id,To=Order[Target],After]{if(H.IsValid())H->MovePluginInOrder(Id,To,After);})));
        };
        if(Index!=INDEX_NONE){MoveEntry(TEXT("Move earlier"),Index-1,false);MoveEntry(TEXT("Move later"),Index+1,true);}
        Menu.AddMenuSeparator();
        if(Id==TEXT("waypoint.map")&&H->WaypointOption(TEXT("dungeon_overlay")))
            Menu.AddMenuEntry(FText::FromString(TEXT("Unpin map from interface")),FText::GetEmpty(),FSlateIcon(),
                FUIAction(FExecuteAction::CreateLambda([H]{if(H.IsValid())H->SetWaypointOption(TEXT("dungeon_overlay"),false);})));
        Menu.AddMenuEntry(FText::FromString(H->IsPluginWindowPinned(Id)?TEXT("Unpin window"):TEXT("Pin window")),FText::GetEmpty(),FSlateIcon(),
            FUIAction(FExecuteAction::CreateLambda([H,Id]{if(H.IsValid())H->SetPluginWindowPinned(Id,!H->IsPluginWindowPinned(Id));})));
        Menu.AddMenuEntry(FText::FromString(TEXT("Plugin settings")),FText::GetEmpty(),FSlateIcon(),
            FUIAction(FExecuteAction::CreateLambda([H,Id]{if(H.IsValid())H->OpenPluginSettings(Id);})));
    }
    FSlateApplication::Get().PushMenu(Owner,FWidgetPath(),Menu.MakeWidget(),E.GetScreenSpacePosition(),FPopupTransitionEffect(FPopupTransitionEffect::ContextMenu));
    return FReply::Handled();
}

void UACEPluginSubsystem::UpdateDesktopDock()
{
    auto* GI=GetGameInstance();auto* V=GI->GetGameViewportClient();
    auto* PC=Cast<AACEPlayerController>(GI->GetFirstLocalPlayerController());
    auto* C=GI->GetSubsystem<UACEClientSubsystem>();
    if(!V||!PC||!C||C->GetSessionState()!=EACESessionState::InWorld||PC->IsVRActive()||PC->IsMobileActive())
    {
        const bool LeavingDesktop=DesktopDock.IsValid()||(PC&&(PC->IsVRActive()||PC->IsMobileActive()));
        RemoveDesktopDock();
        if(LeavingDesktop)CloseDesktopPluginManager(false);
        return;
    }
    if(!DesktopDock)
    {
        // A login manager may contain an embedded plugin. Desktop gameplay
        // instead opens that plugin in its one dock-owned frame.
        CloseDesktopPluginManager(false);
        DesktopDock=SNew(SACEPluginDesktop).Host(this);
        DesktopDock->SetVisibility(TAttribute<EVisibility>::CreateLambda([Weak=TWeakObjectPtr<AACEPlayerController>(PC)]()
            {return Weak.IsValid()&&!Weak->IsDesktopInterfaceHidden()?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed;}));
        V->AddViewportWidgetContent(DesktopDock.ToSharedRef(),1500);
    }
    DesktopDock->Refresh();
    if(!DesktopPanel&&WasPluginWindowOpen(TEXT("__manager")))TogglePanel();
}
void UACEPluginSubsystem::RemoveDesktopDock()
{
    if(DesktopDock)DesktopDock->SaveOverlayLayout();
    if(DesktopDock)if(auto* V=GetGameInstance()->GetGameViewportClient())V->RemoveViewportWidgetContent(DesktopDock.ToSharedRef());
    DesktopDock.Reset();
}
bool UACEPluginSubsystem::OpenPluginWindow(const FString& Id)
{
    if(auto* PC=Cast<AACEPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());PC&&PC->IsMobileActive()&&PC->MobileWidget)
    {
        const FName Page(*(TEXT("Plugin:")+Id));
        if(PC->MobileWidget->Panel!=Page&&!PC->MobileWidget->IsHUDPluginVisible(Id))PC->MobileWidget->OpenPanel(Page);
        return IsPluginWindowOpen(Id);
    }
    UpdateDesktopDock();return DesktopDock&&DesktopDock->Open(Id);
}
void UACEPluginSubsystem::TogglePluginWindow(const FString& Id)
{
    if(auto* PC=Cast<AACEPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());PC && PC->IsMobileActive() && PC->MobileWidget)
    {
        if(Id==TEXT("waypoint.arrow"))
        {
            if(PC->MobileWidget->IsHUDPluginVisible(Id))SetWaypointOption(TEXT("arrow"),false);
            return;
        }
        const FName Page(*(TEXT("Plugin:")+Id));
        if(PC->MobileWidget->Panel==Page)PC->MobileWidget->ClosePanel();
        else if(PC->MobileWidget->IsHUDPluginVisible(Id))PC->MobileWidget->ToggleHUDPlugin(Id);
        else PC->MobileWidget->OpenPanel(Page);
        return;
    }
    UpdateDesktopDock();if(DesktopDock)DesktopDock->Toggle(Id);
}
bool UACEPluginSubsystem::IsPluginWindowOpen(const FString& Id) const
{
    if(auto* PC=Cast<AACEPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());PC && PC->IsMobileActive() && PC->MobileWidget)
        return PC->MobileWidget->Panel==FName(*(TEXT("Plugin:")+Id)) || PC->MobileWidget->IsHUDPluginVisible(Id);
    return DesktopDock&&DesktopDock->IsOpen(Id);
}
bool UACEPluginSubsystem::IsPointInsidePluginWindow(const FString& Id,FVector2D Absolute) const
{return DesktopDock&&DesktopDock->ContainsPoint(Id,Absolute);}
bool UACEPluginSubsystem::WasPluginWindowOpen(const FString& Id) const
{
    // Preserve ledger preferences from versions before ordinary windows saved
    // visibility. Arrow/pinned-map visibility remains owned by waypoint options.
    if(IsLedger(Id))return LedgerOption(Id,TEXT("visible"));
    if(Id==TEXT("waypoint.arrow"))return WaypointOption(TEXT("arrow"));
    const TSharedPtr<FJsonObject>* Visible=nullptr;bool Open=false;
    if(Settings&&Settings->TryGetObjectField(TEXT("_window_visibility"),Visible))(*Visible)->TryGetBoolField(Id,Open);
    return Open;
}
void UACEPluginSubsystem::SavePluginWindowVisibility(const FString& Id,bool Open)
{
    if(!Settings||Id==TEXT("waypoint.arrow"))return;
    if(IsLedger(Id)){SetLedgerOption(Id,TEXT("visible"),Open);return;}
    const TSharedPtr<FJsonObject>* Existing=nullptr;
    auto Visible=Settings->TryGetObjectField(TEXT("_window_visibility"),Existing)?*Existing:MakeShared<FJsonObject>();
    const FString Other=Id==TEXT("waypoint")?TEXT("waypoint.map"):Id==TEXT("waypoint.map")?TEXT("waypoint"):TEXT("");
    bool Previous=false,OtherOpen=false;
    const bool Same=Visible->TryGetBoolField(Id,Previous)&&Previous==Open;
    if(Same&&(Other.IsEmpty()||(Visible->TryGetBoolField(Other,OtherOpen)&&!OtherOpen)))return;
    // Restore only the entry view that owns the frame. A stale alias must not
    // resurrect another interface after the user closes this one.
    if(!Other.IsEmpty())Visible->SetBoolField(Other,false);
    Visible->SetBoolField(Id,Open);Settings->SetObjectField(TEXT("_window_visibility"),Visible);SaveSettings();
}
bool UACEPluginSubsystem::IsPluginBarVisible() const
{
    bool Visible=true;if(Settings)Settings->TryGetBoolField(TEXT("_show_plugin_bar"),Visible);return Visible;
}
void UACEPluginSubsystem::SetPluginBarVisible(bool Visible)
{
    if(!Settings)return;
    Settings->SetBoolField(TEXT("_show_plugin_bar"),Visible);SaveSettings();
    if(DesktopDock)DesktopDock->Refresh();
}
bool UACEPluginSubsystem::IsPluginBarMinimized() const
{
    bool Minimized=false;if(Settings)Settings->TryGetBoolField(TEXT("_plugin_bar_minimized"),Minimized);return Minimized;
}
void UACEPluginSubsystem::SetPluginBarMinimized(bool Minimized)
{
    if(!Settings)return;
    Settings->SetBoolField(TEXT("_plugin_bar_minimized"),Minimized);SaveSettings();
    if(DesktopDock)DesktopDock->Refresh();
}
bool UACEPluginSubsystem::IsPluginBarHorizontal() const
{
    bool Horizontal=false;if(Settings)Settings->TryGetBoolField(TEXT("_plugin_bar_horizontal"),Horizontal);return Horizontal;
}
void UACEPluginSubsystem::SetPluginBarHorizontal(bool Horizontal)
{
    if(!Settings)return;
    Settings->SetBoolField(TEXT("_plugin_bar_horizontal"),Horizontal);Settings->RemoveField(TEXT("_plugin_bar_columns"));SaveSettings();
    if(DesktopDock)DesktopDock->Refresh();
}
int32 UACEPluginSubsystem::GetPluginBarColumns() const
{
    double Columns=0;if(Settings)Settings->TryGetNumberField(TEXT("_plugin_bar_columns"),Columns);
    return FMath::IsFinite(Columns)?FMath::TruncToInt(FMath::Clamp(Columns,0.,256.)):0;
}
void UACEPluginSubsystem::SetPluginBarColumns(int32 Columns,bool Persist)
{
    if(!Settings)Settings=MakeShared<FJsonObject>();
    Settings->SetNumberField(TEXT("_plugin_bar_columns"),FMath::Clamp(Columns,0,256));
    if(Persist)SaveSettings();
    if(DesktopDock)DesktopDock->Refresh();
}
bool UACEPluginSubsystem::IsPluginBarLarge() const
{
    bool Large=false;if(Settings)Settings->TryGetBoolField(TEXT("_plugin_bar_large"),Large);return Large;
}
void UACEPluginSubsystem::SetPluginBarLarge(bool Large)
{
    if(!Settings)return;
    Settings->SetBoolField(TEXT("_plugin_bar_large"),Large);SaveSettings();
    if(DesktopDock)DesktopDock->Refresh();
}
bool UACEPluginSubsystem::ArePluginBarLabelsVisible() const
{
    bool Labels=false;if(Settings)Settings->TryGetBoolField(TEXT("_plugin_bar_labels"),Labels);return Labels;
}
void UACEPluginSubsystem::SetPluginBarLabelsVisible(bool Labels)
{
    if(!Settings)return;
    Settings->SetBoolField(TEXT("_plugin_bar_labels"),Labels);SaveSettings();
    if(DesktopDock)DesktopDock->Refresh();
}
bool UACEPluginSubsystem::IsPluginBarUnlocked() const
{
    const auto* Client=GetGameInstance()->GetSubsystem<UACEClientSubsystem>();
    const auto* Manager=Client?Client->GetUIElementManager():nullptr;
    return !Manager||!Manager->IsUiLocked();
}
FVector2D UACEPluginSubsystem::GetPluginWindowPosition(const FString& Id,const FVector2D& Default) const
{
    const TSharedPtr<FJsonObject>* Positions=nullptr;
    const TSharedPtr<FJsonObject>* Point=nullptr;double X,Y;
    if(Settings&&Settings->TryGetObjectField(TEXT("_window_positions"),Positions)&&(*Positions)->TryGetObjectField(Id,Point)
        &&(*Point)->TryGetNumberField(TEXT("x"),X)&&(*Point)->TryGetNumberField(TEXT("y"),Y)&&FMath::IsFinite(X)&&FMath::IsFinite(Y))return FVector2D(X,Y);
    return Default;
}
void UACEPluginSubsystem::SavePluginWindowPosition(const FString& Id,const FVector2D& Position)
{
    if(!Settings||!FMath::IsFinite(Position.X)||!FMath::IsFinite(Position.Y))return;
    const TSharedPtr<FJsonObject>* Existing=nullptr;
    auto Positions=Settings->TryGetObjectField(TEXT("_window_positions"),Existing)?*Existing:MakeShared<FJsonObject>();
    auto Point=MakeShared<FJsonObject>();Point->SetNumberField(TEXT("x"),Position.X);Point->SetNumberField(TEXT("y"),Position.Y);
    Positions->SetObjectField(Id,Point);Settings->SetObjectField(TEXT("_window_positions"),Positions);SaveSettings();
}
