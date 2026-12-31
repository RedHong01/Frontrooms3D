#include "FrontRoomsLookSettings.h"

#include "FrontRoomsLookPreferences.h"

namespace FrontRoomsLookSettings
{
    using namespace FrontRoomsDesktopSettingsRows;
    using FrontRoomsLookPreferences::EChoice;

    namespace
    {
        FText Word(const TCHAR* Text) { return FText::FromString(Text); }

        struct FRows
        {
            TSharedRef<FFocus> Focus;
            FSimpleDelegate Changed;
            TArray<TSharedRef<SWidget>>& Out;

            FChoice Choice(EChoice Which, int32 Value, FText Name, FText Note, FName Tag = NAME_None) const
            {
                return {MoveTemp(Name), MoveTemp(Note), Tag,
                    TAttribute<bool>::CreateLambda([Which, Value] { return FrontRoomsLookPreferences::Get(Which) == Value; }),
                    FOnClicked::CreateLambda([Which, Value, After = Changed]
                    {
                        FrontRoomsLookPreferences::Save(Which, Value);
                        After.ExecuteIfBound();
                        return FReply::Handled();
                    })};
            }

            void Switch(EChoice Which, const TCHAR* Name, const TCHAR* Sentence, const TCHAR* Tag, FText Off = {}, FText On = {}) const
            {
                Out.Add(SwitchRow(Focus, Word(Name), Word(Sentence), Tag,
                    TAttribute<bool>::CreateLambda([Which] { return FrontRoomsLookPreferences::Get(Which) != 0; }),
                    [Which, After = Changed](bool bOn)
                    {
                        FrontRoomsLookPreferences::Save(Which, bOn);
                        After.ExecuteIfBound();
                    }, FrontRoomsLookPreferences::Default(Which) != 0, MoveTemp(Off), MoveTemp(On)));
            }

            /** The stops stand evenly, one step each, whatever their numbers. */
            void Slider(EChoice Which, const TCHAR* Name, const TCHAR* Sentence, const TCHAR* Tag,
                TConstArrayView<const TCHAR*> Notes = {}) const
            {
                const auto Stops = FrontRoomsLookPreferences::Stops(Which);
                TArray<FChoice> Choices;
                TArray<float> Positions;
                for (int32 Index = 0; Index < Stops.Num(); ++Index)
                {
                    Choices.Add(Choice(Which, Stops[Index], FText::FromString(FString::Printf(TEXT("%d%%"), Stops[Index])),
                        Notes.IsValidIndex(Index) ? Word(Notes[Index]) : FText()));
                    Positions.Add(float(Index) / (Stops.Num() - 1));
                }
                Out.Add(SliderRow(Focus, Word(Name), Word(Sentence), Tag, MoveTemp(Choices), MoveTemp(Positions),
                    Stops.IndexOfByKey(FrontRoomsLookPreferences::Default(Which))));
            }

            void Mouse() const
            {
                Slider(EChoice::MouseSensitivity, TEXT("MOUSE SENSITIVITY"),
                    TEXT("How far the view turns as you move the mouse. 100% is the game's own speed; lower it to look finely at small things."),
                    TEXT("FrontRooms.Pause.MouseSensitivity"));
                Switch(EChoice::InvertMouse, TEXT("INVERT MOUSE"), TEXT("Moving the mouse up looks down."),
                    TEXT("FrontRooms.Pause.InvertMouse"), Word(TEXT("MOUSE UP · LOOK UP")), Word(TEXT("MOUSE UP · LOOK DOWN")));
            }

            void Pad() const
            {
                Slider(EChoice::PadLookSpeed, TEXT("CONTROLLER LOOK SPEED"),
                    TEXT("How fast the right stick turns the view. 100% turns 160° a second at full tilt."),
                    TEXT("FrontRooms.Pause.PadLookSpeed"), {TEXT("80°/S"), TEXT(""), TEXT("160°/S"), TEXT(""), TEXT("240°/S")});
                Switch(EChoice::InvertPad, TEXT("INVERT CONTROLLER"), TEXT("Pushing the right stick up looks down."),
                    TEXT("FrontRooms.Pause.InvertPad"), Word(TEXT("STICK UP · LOOK UP")), Word(TEXT("STICK UP · LOOK DOWN")));
                Out.Add(Segments(Focus, Word(TEXT("CONTROLLER RESPONSE")),
                    Word(TEXT("How the right stick's push becomes turning speed. CURVED turns slowly for a small push and fast at full tilt; LINEAR turns in step with the push; PRECISE is slower still for a small push.")),
                    {
                        Choice(EChoice::PadResponse, 0, Word(TEXT("LINEAR")), Word(TEXT("EVEN")), TEXT("FrontRooms.Pause.PadResponse")),
                        Choice(EChoice::PadResponse, 1, Word(TEXT("CURVED")), Word(TEXT("FINE AIM"))),
                        Choice(EChoice::PadResponse, 2, Word(TEXT("PRECISE")), Word(TEXT("FINEST AIM")))
                    }, FrontRoomsLookPreferences::Default(EChoice::PadResponse)));
                Slider(EChoice::PadDeadZone, TEXT("CONTROLLER DEAD ZONE"),
                    TEXT("How far the sticks move before they count. Raise it if the view drifts on its own; lower it for a lighter touch."),
                    TEXT("FrontRooms.Pause.PadDeadZone"));
            }
        };
    }

    void Append(TSharedRef<FFocus> Focus, FSimpleDelegate Changed, TArray<TSharedRef<SWidget>>& Rows)
    {
        const FRows Build{Focus, MoveTemp(Changed), Rows};
        Rows.Add(Section(Word(TEXT("LOOK"))));
        const bool bPadFirst = FrontRoomsLookPreferences::IsPadInUse();
        if (bPadFirst) Build.Pad();
        Build.Mouse();
        if (!bPadFirst) Build.Pad();
        Build.Slider(EChoice::VerticalLook, TEXT("VERTICAL LOOK"),
            TEXT("How fast the view turns up and down against left and right, with the mouse, a controller or a drag. 100% keeps the game's own balance."),
            TEXT("FrontRooms.Pause.VerticalLook"));

        Rows.Add(Section(Word(TEXT("HAPTICS"))));
        Build.Switch(EChoice::PadRumble, TEXT("CONTROLLER VIBRATION"),
            TEXT("A controller in hand rumbles for doors, glass, being seen and being caught. Some controllers on a Mac do not rumble."),
            TEXT("FrontRooms.Pause.PadRumble"));
        Build.Slider(EChoice::PadRumbleStrength, TEXT("VIBRATION STRENGTH"), TEXT("How hard the controller rumbles."),
            TEXT("FrontRooms.Pause.PadRumbleStrength"));
    }
}
