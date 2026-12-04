// Author: fsb3rke
// 04/12/2026

#include "ui/app.hpp"

int main() {
    ui::App app;
    if (!app.init()) {
        return 1;
    }
    app.run();
    return 0;
}
