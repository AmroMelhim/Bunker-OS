// Asks before an action that can't be undone.
#pragma once

#include <functional>

#include "core/Screen.h"

class ConfirmScreen : public Screen {
public:
    ConfirmScreen(const char* question, const char* detail, std::function<void()> onConfirm)
        : _question(question), _detail(detail), _onConfirm(std::move(onConfirm)) {}
    Expression face() const override { return Expression::Suspicious; }
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;

private:
    const char* _question;
    const char* _detail;
    std::function<void()> _onConfirm;
};
