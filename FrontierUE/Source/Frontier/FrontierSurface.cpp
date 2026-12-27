#include "FrontierPlayerController.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"

bool AFrontierPlayerController::InputTouch(FTouchId TouchId, ETouchType::Type Type, const FVector2D& TouchLocation, float Force, uint64 Timestamp)
{
    // A move or release may already have overwritten GetInputTouchState by
    // the next tick. Hit-test the press at its original position.
    const int32 Finger = int32(TouchId.GetIndex());
    if (Type == ETouchType::Began && Finger >= 0 && Finger < UE_ARRAY_COUNT(TouchBegin))
        TouchBegin[Finger] = TouchLocation;
    return Super::InputTouch(TouchId, Type, TouchLocation, Force, Timestamp);
}

void AFrontierPlayerController::CaptureSurface(UCanvas& Board)
{
    if (!Board.Canvas || Board.SizeX <= 0 || Board.SizeY <= 0) return;
    GetViewportSize(DisplayPixels.X, DisplayPixels.Y);
    HudPixels = FIntPoint(Board.SizeX, Board.SizeY);
    const FVector Offset = Board.Canvas->GetTransform().GetOrigin();
    HudOrigin = FVector2D(Offset.X, Offset.Y);
}

FFrontierSurface::FFrontierSurface(APlayerController& Controller, int32& Width, int32& Height)
    : PC(Controller), Local(Cast<AFrontierPlayerController>(&Controller))
{
    PC.GetViewportSize(Width, Height);
    if (Local && Local->DisplayPixels == FIntPoint(Width, Height) && Local->HudPixels.X > 0)
    {
        Width = Local->HudPixels.X;
        Height = Local->HudPixels.Y;
        Origin = Local->HudOrigin;
    }
}

bool FFrontierSurface::Contact(int32 Index, float& X, float& Y, bool& Down) const
{
    check(Index >= 0 && Index < UE_ARRAY_COUNT(Local->TouchBegin));
    PC.GetInputTouchState(static_cast<ETouchIndex::Type>(Index), X, Y, Down);
    const bool Pressed = PC.WasInputKeyJustPressed(EKeys::TouchKeys[Index]);
    const FVector2D Raw = Pressed && Local ? Local->TouchBegin[Index] : FVector2D(X, Y);
    X = float(Raw.X - Origin.X);
    Y = float(Raw.Y - Origin.Y);
    return Pressed;
}

bool FFrontierSurface::Pointer(float& X, float& Y) const
{
    if (!PC.GetMousePosition(X, Y)) return false;
    X -= float(Origin.X);
    Y -= float(Origin.Y);
    return true;
}

bool FFrontierSurface::Tap(float& X, float& Y) const
{
    bool AnyDown = false;
    for (int32 Finger = 0; Finger < UE_ARRAY_COUNT(Local->TouchBegin); ++Finger)
    {
        bool Down = false;
        if (Contact(Finger, X, Y, Down)) return true;
        AnyDown |= Down;
    }
    return !AnyDown && PC.WasInputKeyJustPressed(EKeys::LeftMouseButton) && Pointer(X, Y);
}
