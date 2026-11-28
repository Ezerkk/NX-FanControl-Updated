// main.cpp
// Define TESLA_INIT_IMPL before including tesla.hpp to get the implementations
#define TESLA_INIT_IMPL
#include <exception_wrap.hpp>
#include <tesla.hpp>
#include "main_menu.hpp"

class NxFanControlOverlay : public tsl::Overlay {
public:
    virtual void initServices() override {
        // libultrahand already mounts sdmc and initializes pmdmnt/setsys/etc.
        pmshellInitialize();
    }

    virtual void exitServices() override {
        pmshellExit();
    }

    virtual std::unique_ptr<tsl::Gui> loadInitialGui() override {
        return initially<MainMenu>();
    }
};

int main(int argc, char **argv) {
    return tsl::loop<NxFanControlOverlay>(argc, argv);
}
