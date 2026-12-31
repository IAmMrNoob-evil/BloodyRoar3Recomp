#pragma once
// What the rest of the program needs from the modding framework.
class PS2Runtime;

namespace br3_mods
{
    // Loads the mods. Call when the game's functions are in place and before it runs.
    void start(PS2Runtime &runtime);

    // Window thread, inside an ImGui frame.
    bool wantsToDraw(); // is there anything for drawOverlays?
    void drawOverlays();
    void drawTab(); // the page "Mods" of the F2 menu

    void setWidescreen(bool on); // the scene for a 16:9 picture
    bool movieRuns();            // the videos are 4:3
}
