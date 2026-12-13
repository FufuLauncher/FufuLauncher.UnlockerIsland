/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <cstdint>

namespace PageShortcuts
{
    class Hotkey
    {
        int key = 0;
        bool wasDown = false;

    public:
        bool Update(int currentKey, bool down, bool enabled, bool focused)
        {
            down = currentKey > 0 && currentKey < 256 && down;
            // Track key state while disabled or unfocused to avoid delayed presses.
            // A newly bound key must be released before it can trigger.
            const bool pressed = currentKey == key && down && !wasDown;
            key = currentKey;
            wasDown = down;
            return pressed && enabled && focused;
        }
    };

    class Pages
    {
        enum class State { Closed, Opening, Open, Closing };
        State state = State::Closed;
        uint64_t since = 0;

    public:
        bool IsBusy() const { return state != State::Closed; }

        void BeginOpening(uint64_t now)
        {
            state = State::Opening;
            since = now;
        }

        void Update(uint64_t now, bool active)
        {
            if (active)
            {
                state = State::Open;
                return;
            }

            // Wait for asynchronous creation; allow retry if opening never completes.
            if (state == State::Opening && now - since >= 5000)
                state = State::Closed;
            else if (state == State::Open)
            {
                state = State::Closing;
                since = now;
            }
            // A brief inactive sample during a page transition is not a close.
            else if (state == State::Closing && now - since >= 250)
                state = State::Closed;
        }
    };
}
