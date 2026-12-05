#import <UIKit/UIKit.h>
#import <dispatch/dispatch.h>

extern "C" void FrontRoomsPlayIOSHaptic(int Style, float Intensity)
{
    dispatch_async(dispatch_get_main_queue(), ^{
        if (UIDevice.currentDevice.userInterfaceIdiom != UIUserInterfaceIdiomPhone) return;
        if (Style == 0)
        {
            static UISelectionFeedbackGenerator* Selection = [[UISelectionFeedbackGenerator alloc] init];
            [Selection selectionChanged];
            return;
        }

        UIImpactFeedbackStyle ImpactStyle;
        switch (Style)
        {
        case 1: ImpactStyle = UIImpactFeedbackStyleLight; break;
        case 2: ImpactStyle = UIImpactFeedbackStyleMedium; break;
        case 3: ImpactStyle = UIImpactFeedbackStyleHeavy; break;
        case 4: ImpactStyle = UIImpactFeedbackStyleRigid; break;
        case 5: ImpactStyle = UIImpactFeedbackStyleSoft; break;
        default: return;
        }
        static UIImpactFeedbackGenerator* Generators[6] = {};
        if (!Generators[Style])
            Generators[Style] = [[UIImpactFeedbackGenerator alloc] initWithStyle:ImpactStyle];
        [Generators[Style] impactOccurredWithIntensity:Intensity];
    });
}
