// Automated checks for keyboard and controller remapping, stick dead zones, right stick sensitivity and their
// settings.toml round trip. They need no game files, display or controller.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>
#include <string>

#include <SDL3/SDL_scancode.h>
#include <toml++/toml.hpp>

#include "common/controls.h"

namespace {

int g_failures = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        if (!(cond)) {                                                              \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                           \
        }                                                                           \
    } while (0)

#define CHECK_EQ(a, b)                                                                                   \
    do {                                                                                                 \
        const long long va = static_cast<long long>(a);                                                   \
        const long long vb = static_cast<long long>(b);                                                   \
        if (va != vb) {                                                                                   \
            std::fprintf(stderr, "%s:%d: CHECK_EQ failed: %s (%lld) != %s (%lld)\n", __FILE__, __LINE__, #a, \
                         va, #b, vb);                                                                        \
            ++g_failures;                                                                                \
        }                                                                                                \
    } while (0)

void TestDefaults() {
    controls::Controls c;
    CHECK_EQ(c.deadzone_left, 0);
    CHECK_EQ(c.deadzone_right, 0);
    CHECK_EQ(c.right_sensitivity, 100);
    std::set<int> pads, keys;
    for (int i = 0; i < controls::kPadInputCount; i++) {
        CHECK_EQ(c.pad[size_t(i)], controls::DefaultPad(i));
        pads.insert(c.pad[size_t(i)]);
    }
    for (int i = 0; i < controls::kKeyActionCount; i++) {
        CHECK_EQ(c.key[size_t(i)], controls::DefaultKey(i));
        keys.insert(c.key[size_t(i)]);
    }
    // every action has its own controller input and key
    CHECK_EQ(pads.size(), size_t(controls::kPadInputCount));
    CHECK_EQ(keys.size(), size_t(controls::kKeyActionCount));
    // no keyboard action is left unbound
    for (int key : c.key) CHECK(key > 0 && key < SDL_SCANCODE_COUNT);
}

void TestRemappingSwaps() {
    controls::Controls c;
    const int a = controls::kPadA;
    const int b = controls::kPadB;
    const int old_a = c.pad[size_t(a)];
    const int old_b = c.pad[size_t(b)];
    controls::AssignPad(c, a, old_b);
    // assigning a used button gives its old button to the other action
    CHECK_EQ(c.pad[size_t(a)], old_b);
    CHECK_EQ(c.pad[size_t(b)], old_a);

    const int lx = controls::kKeyStickLXPos;
    const int rx = controls::kKeyStickRXPos;
    const int old_lx = c.key[size_t(lx)];
    const int old_rx = c.key[size_t(rx)];
    controls::AssignKey(c, lx, old_rx);
    CHECK_EQ(c.key[size_t(lx)], old_rx);
    CHECK_EQ(c.key[size_t(rx)], old_lx);

    // an invalid target or source leaves the layout alone
    const controls::Controls before = c;
    controls::AssignPad(c, -1, 0);
    controls::AssignPad(c, 0, controls::kPadInputCount);
    controls::AssignKey(c, 0, 0);
    controls::AssignKey(c, controls::kKeyActionCount, SDL_SCANCODE_A);
    CHECK(c.pad == before.pad);
    CHECK(c.key == before.key);
}

void TestDeadzones() {
    int16_t x = 2000, y = 0;
    controls::ApplyDeadzone(x, y, 10);  // inside 10%
    CHECK_EQ(x, 0);
    CHECK_EQ(y, 0);

    x = 2000;
    y = 2000;  // radial magnitude 8.6%, still inside
    controls::ApplyDeadzone(x, y, 10);
    CHECK_EQ(x, 0);
    CHECK_EQ(y, 0);

    // a pushed stick outside the zone moves out smoothly to full scale
    x = 5000;
    y = 0;
    controls::ApplyDeadzone(x, y, 10);
    CHECK(x > 0 && x < 5000);
    CHECK_EQ(y, 0);

    x = 32767;
    y = 0;
    controls::ApplyDeadzone(x, y, 10);  // full push stays full
    CHECK_EQ(x, 32767);
    CHECK_EQ(y, 0);

    // zero dead zone changes nothing
    x = 123;
    y = -456;
    controls::ApplyDeadzone(x, y, 0);
    CHECK_EQ(x, 123);
    CHECK_EQ(y, -456);

    // out of range percentages are clamped to 0..40
    x = 10000;
    y = 0;
    controls::ApplyDeadzone(x, y, 500);
    CHECK_EQ(x, 0);  // 40% or more? 10000/32767 = 30.5%, inside the clamped 40%
    x = 3000;
    y = 0;
    controls::ApplyDeadzone(x, y, -50);  // clamped to 0, untouched
    CHECK_EQ(x, 3000);
}

void TestTransformPad() {
    controls::Controls c;
    // swap A and B on the controller
    controls::AssignPad(c, controls::kPadA, controls::kPadB);
    // swap D-pad up and Start
    controls::AssignPad(c, controls::kPadUp, controls::kPadStart);
    // left dead zone 10%, right 0% so only the left stick is affected
    c.deadzone_left = 10;
    c.deadzone_right = 0;

    input::Pad raw;
    raw.connected = true;
    raw.buttons = uint16_t(1u << controls::kPadStart);  // physical Start
    raw.analog[controls::kPadB - 8] = 200;  // physical B
    raw.analog[controls::kPadA - 8] = 100;  // physical A
    raw.lx = 2000;  // inside the left dead zone
    raw.ly = 0;
    raw.rx = 2000;  // right stick left alone
    raw.ry = 0;

    const input::Pad out = controls::TransformPad(raw, c);
    CHECK(out.connected);
    CHECK(out.buttons & (1u << controls::kPadUp));  // Start's physical button now maps to Up
    CHECK(!(out.buttons & (1u << controls::kPadStart)));
    CHECK_EQ(out.analog[controls::kPadA - 8], 200);
    CHECK_EQ(out.analog[controls::kPadB - 8], 100);
    CHECK_EQ(out.lx, 0);
    CHECK_EQ(out.rx, 2000);

    // right dead zone works independently
    c.deadzone_left = 0;
    c.deadzone_right = 10;
    const input::Pad out2 = controls::TransformPad(raw, c);
    CHECK_EQ(out2.lx, 2000);
    CHECK_EQ(out2.rx, 0);

    // a digital action and an analog button can trade inputs: D-pad Up on physical A, A on physical Up
    controls::Controls cross;
    controls::AssignPad(cross, controls::kPadUp, controls::kPadA);
    CHECK_EQ(cross.pad[controls::kPadUp], controls::kPadA);
    CHECK_EQ(cross.pad[controls::kPadA], controls::kPadUp);
    input::Pad analogRaw;
    analogRaw.connected = true;
    analogRaw.analog[0] = 255;  // physical A
    const input::Pad analogOut = controls::TransformPad(analogRaw, cross);
    CHECK(analogOut.buttons & (1u << controls::kPadUp));
    CHECK_EQ(analogOut.analog[0], 0);
    input::Pad digitalRaw;
    digitalRaw.connected = true;
    digitalRaw.buttons = uint16_t(1u << controls::kPadUp);  // physical D-pad Up
    const input::Pad digitalOut = controls::TransformPad(digitalRaw, cross);
    CHECK(!(digitalOut.buttons & (1u << controls::kPadUp)));
    CHECK_EQ(digitalOut.analog[0], 255);
    // a trigger is analog for the digital action too, once past halfway
    controls::AssignPad(cross, controls::kPadDown, controls::kPadRT);
    input::Pad triggerRaw;
    triggerRaw.analog[controls::kPadRT - 8] = 127;
    CHECK(!(controls::TransformPad(triggerRaw, cross).buttons & (1u << controls::kPadDown)));
    triggerRaw.analog[controls::kPadRT - 8] = 128;
    CHECK(controls::TransformPad(triggerRaw, cross).buttons & (1u << controls::kPadDown));
}

void TestSensitivity() {
    input::Pad p;
    p.rx = 1000;
    p.ry = -2000;
    controls::ApplyRightSensitivity(p, 50);
    CHECK_EQ(p.rx, 500);
    CHECK_EQ(p.ry, -1000);

    p.rx = 1000;
    p.ry = -2000;
    controls::ApplyRightSensitivity(p, 100);
    CHECK_EQ(p.rx, 1000);
    CHECK_EQ(p.ry, -2000);

    p.rx = 20000;
    p.ry = -20000;
    controls::ApplyRightSensitivity(p, 200);
    CHECK_EQ(p.rx, 32767);
    CHECK_EQ(p.ry, -32768);

    // out of range percentages are clamped to 50..300
    p.rx = 1000;
    p.ry = -1000;
    controls::ApplyRightSensitivity(p, 10);
    CHECK_EQ(p.rx, 500);
    CHECK_EQ(p.ry, -500);
    p.rx = 20000;
    p.ry = 0;
    controls::ApplyRightSensitivity(p, 500);
    CHECK_EQ(p.rx, 32767);
}

void TestSettingsRoundTrip() {
    controls::Controls saved;
    controls::AssignPad(saved, controls::kPadX, controls::kPadY);
    controls::AssignKey(saved, controls::kKeyUp, SDL_SCANCODE_W);
    saved.deadzone_left = 12;
    saved.deadzone_right = 33;
    saved.right_sensitivity = 175;

    toml::table root;
    controls::SaveSettings(&root, saved);
    CHECK(root["controls"][ "deadzone_left"].value<int64_t>().value_or(-1) == 12);
    CHECK(root["controls"]["deadzone_right"].value<int64_t>().value_or(-1) == 33);
    CHECK(root["controls"]["right_stick_sensitivity"].value<int64_t>().value_or(-1) == 175);

    // serialize it, parse it again and load it back
    std::ostringstream text;
    text << root;
    toml::table parsed = toml::parse(text.str());
    controls::Controls loaded;
    loaded.deadzone_left = 40;
    controls::LoadSettings(&parsed, loaded);
    CHECK(loaded.pad == saved.pad);
    CHECK(loaded.key == saved.key);
    CHECK_EQ(loaded.deadzone_left, 12);
    CHECK_EQ(loaded.deadzone_right, 33);
    CHECK_EQ(loaded.right_sensitivity, 175);
}

void TestBrokenValues() {
    toml::table root = toml::parse(R"(
[controls]
deadzone_left = "not a number"
deadzone_right = 999
right_stick_sensitivity = 1

[controls.keyboard]
up = 99999
down = "bad"
left = 0
right = 72

[controls.pad]
up = -3
down = 99
left = 5
a = 2
)");

    controls::Controls c;
    c.deadzone_left = 15;
    c.deadzone_right = 15;
    c.right_sensitivity = 150;
    controls::LoadSettings(&root, c);
    // broken values fall back to defaults, numbers out of range clamp
    CHECK_EQ(c.deadzone_left, 0);  // wrong type: ignored and stays default
    CHECK_EQ(c.deadzone_right, 40);
    CHECK_EQ(c.right_sensitivity, 50);
    CHECK_EQ(c.key[controls::kKeyUp], controls::DefaultKey(controls::kKeyUp));      // out of range scancode
    CHECK_EQ(c.key[controls::kKeyDown], controls::DefaultKey(controls::kKeyDown));  // wrong type
    CHECK_EQ(c.key[controls::kKeyLeft], controls::DefaultKey(controls::kKeyLeft));  // scancode 0 invalid
    CHECK_EQ(c.key[controls::kKeyRight], 72);
    CHECK_EQ(c.pad[controls::kPadUp], controls::DefaultPad(controls::kPadUp));
    CHECK_EQ(c.pad[controls::kPadDown], controls::DefaultPad(controls::kPadDown));
    CHECK_EQ(c.pad[controls::kPadLeft], 5);
    CHECK_EQ(c.pad[controls::kPadA], 2);

    // missing table means defaults
    toml::table empty;
    controls::Controls d;
    d.deadzone_left = 20;
    controls::LoadSettings(&empty, d);
    CHECK_EQ(d.deadzone_left, 0);
    CHECK_EQ(d.right_sensitivity, 100);
}

void TestDuplicateStoredBindings() {
    // a hand-edited file with two actions on the same key must still leave a usable layout
    toml::table root = toml::parse(R"(
[controls.pad]
up = 9
down = 9
[controls.keyboard]
up = 44
down = 44
)");
    controls::Controls c;
    controls::LoadSettings(&root, c);
    std::set<int> pads, keys;
    for (int i = 0; i < controls::kPadInputCount; i++) pads.insert(c.pad[size_t(i)]);
    for (int i = 0; i < controls::kKeyActionCount; i++) keys.insert(c.key[size_t(i)]);
    CHECK_EQ(pads.size(), size_t(controls::kPadInputCount));
    CHECK_EQ(keys.size(), size_t(controls::kKeyActionCount));
}

}  // namespace

int main() {
    TestDefaults();
    TestRemappingSwaps();
    TestDeadzones();
    TestTransformPad();
    TestSensitivity();
    TestSettingsRoundTrip();
    TestBrokenValues();
    TestDuplicateStoredBindings();
    if (g_failures) {
        std::fprintf(stderr, "%d control check(s) failed\n", g_failures);
        return EXIT_FAILURE;
    }
    std::puts("controls tests passed");
    return EXIT_SUCCESS;
}
