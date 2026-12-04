// FrontRooms settings: the one iOS value the phone's text size starts from (FrontRoomsSettings.PhoneTextDefault).
// UIKit only (no extra framework to link). Called on Unity's main thread.

#import <UIKit/UIKit.h>

// The body style's point size at the player's text size setting: 17 at the system default (Large), more above it,
// up to 53 at the largest accessibility size. Above 17, the in-game phone's first text size is LARGE.
extern "C" float FrontRoomsPreferredBodyPointSize(void)
{
    return (float)[UIFont preferredFontForTextStyle:UIFontTextStyleBody].pointSize;
}
