// SPDX-License-Identifier: GPL-3.0-or-later
#include "Vst3Host.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <functional>
#include <dlfcn.h>
#include <iostream>
#include <poll.h>
#include <vector>

namespace smoke
{
using namespace Steinberg::Linux;
using Clock = std::chrono::steady_clock;

class RunLoop final : public HostObject<IRunLoop>
{
public:
    RunLoop() : HostObject(INLINE_UID_OF(IRunLoop)) {}

    tresult PLUGIN_API registerEventHandler(IEventHandler* handler, FileDescriptor fd) override
    {
        handler->addRef();
        descriptors.push_back({handler, fd});
        return kResultOk;
    }

    tresult PLUGIN_API unregisterEventHandler(IEventHandler* handler) override
    {
        std::erase_if(descriptors, [handler](auto& entry) {
            if (entry.handler != handler)
                return false;
            handler->release();
            return true;
        });
        return kResultOk;
    }

    tresult PLUGIN_API registerTimer(ITimerHandler* handler, TimerInterval milliseconds) override
    {
        const auto interval = std::chrono::milliseconds(std::clamp<TimerInterval>(milliseconds, 1, 60000));
        handler->addRef();
        timers.push_back({handler, interval, Clock::now() + interval});
        return kResultOk;
    }

    tresult PLUGIN_API unregisterTimer(ITimerHandler* handler) override
    {
        std::erase_if(timers, [handler](auto& entry) {
            if (entry.handler != handler)
                return false;
            handler->release();
            return true;
        });
        return kResultOk;
    }

    void pumpFor(std::chrono::milliseconds duration)
    {
        const auto end = Clock::now() + duration;
        while (Clock::now() < end)
        {
            const auto fds = descriptors;
            std::vector<pollfd> wait;
            for (const auto& entry : fds)
                wait.push_back({entry.fd, POLLIN, 0});
            poll(wait.data(), wait.size(), 8);
            for (std::size_t i = 0; i < wait.size(); ++i)
            {
                const auto& entry = fds[i];
                if ((wait[i].revents & POLLIN) != 0 &&
                    std::any_of(descriptors.begin(), descriptors.end(), [&entry](const auto& now) {
                        return now.handler == entry.handler && now.fd == entry.fd;
                    }))
                {
                    entry.handler->addRef();
                    entry.handler->onFDIsSet(entry.fd);
                    entry.handler->release();
                }
            }
            const auto current = Clock::now();
            std::vector<ITimerHandler*> due;
            for (auto& entry : timers)
                if (entry.next <= current)
                {
                    entry.next = current + entry.interval;
                    entry.handler->addRef();
                    due.push_back(entry.handler);
                }
            for (auto* handler : due)
            {
                if (std::any_of(timers.begin(), timers.end(), [handler](const auto& entry) {
                    return handler == entry.handler;
                }))
                    handler->onTimer();
                handler->release();
            }
        }
    }

    ~RunLoop()
    {
        for (auto& descriptor : descriptors)
            descriptor.handler->release();
        for (auto& entry : timers)
            entry.handler->release();
    }

private:
    struct Descriptor { IEventHandler* handler; FileDescriptor fd; };
    struct Timer { ITimerHandler* handler; std::chrono::milliseconds interval; Clock::time_point next; };
    std::vector<Descriptor> descriptors;
    std::vector<Timer> timers;
};

class Frame final : public HostObject<IPlugFrame>
{
public:
    Frame(Display* d, Window w) : HostObject(INLINE_UID_OF(IPlugFrame)), display(d), window(w) {}
    tresult PLUGIN_API queryInterface(const TUID id, void** object) override
    {
        if (sameId(id, INLINE_UID_OF(IRunLoop)))
            return loop.queryInterface(id, object);
        return HostObject::queryInterface(id, object);
    }

    tresult PLUGIN_API resizeView(IPlugView* view, ViewRect* area) override
    {
        if (!view || !area || area->getWidth() <= 0 || area->getHeight() <= 0)
            return kInvalidArgument;
        XResizeWindow(display, window, static_cast<unsigned>(area->getWidth()),
                                      static_cast<unsigned>(area->getHeight()));
        XFlush(display);
        return view->onSize(area);
    }

    RunLoop loop;
private:
    Display* display;
    Window window;
};

void capture(Display* display, Window window, const ViewRect& area, const char* path)
{
    XSync(display, False);
    const auto width = static_cast<unsigned>(area.getWidth());
    const auto height = static_cast<unsigned>(area.getHeight());
    auto* image = XGetImage(display, window, 0, 0, width, height, AllPlanes, ZPixmap);
    require(image != nullptr, "X11 editor image");
    const auto component = [](unsigned long pixel, unsigned long mask)
    {
        if (mask == 0)
            return 0u;
        const auto shift = std::countr_zero(mask);
        return static_cast<unsigned>(((pixel & mask) >> shift) * 255 / (mask >> shift));
    };
    std::ofstream file(path, std::ios::binary);
    file << "P6\n" << width << ' ' << height << "\n255\n";
    unsigned orange = 0;
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x)
        {
            const auto pixel = XGetPixel(image, x, y);
            const auto r = component(pixel, image->red_mask);
            const auto g = component(pixel, image->green_mask);
            const auto b = component(pixel, image->blue_mask);
            orange += (g > 160 && g > r + 24 && g > b + 12) || (r > 180 && r > g + 30 && g > b + 32);
            file.put(static_cast<char>(r)); file.put(static_cast<char>(g)); file.put(static_cast<char>(b));
        }
    XDestroyImage(image);
    require(file.good() && orange > 120, "editor did not paint controls");
}
} // namespace smoke

void checkEditor(Steinberg::Vst::IEditController& controller, const std::filesystem::path& path,
                 const std::function<void(int)>& scene, const std::function<void()>& render)
{
    using namespace smoke;
    using namespace std::chrono_literals;
    std::filesystem::create_directories(path);
    auto* display = XOpenDisplay(nullptr);
    require(display, "open X11 display");
    const auto window = XCreateSimpleWindow(display, DefaultRootWindow(display), 45, 62, 1060, 676, 0, 0, 0);
    auto* xtst = dlopen("libXtst.so.6", RTLD_NOW | RTLD_LOCAL);
    require(xtst, "XTest");
    Frame frame(display, window);
    {
        Ref<IPlugView> view(controller.createView(Steinberg::Vst::ViewType::kEditor));
        require(view && view->isPlatformTypeSupported(kPlatformTypeX11EmbedWindowID) == kResultOk, "X11 editor");
        require(view->setFrame(&frame) == kResultOk, "host view frame");
        ViewRect initial;
        require(view->getSize(&initial) == kResultOk && initial.getWidth() == 1060 && initial.getHeight() == 676,
                "real default size");
        XMapWindow(display, window);
        XSync(display, False);
        require(view->attached(reinterpret_cast<void*>(static_cast<std::uintptr_t>(window)),
                               kPlatformTypeX11EmbedWindowID) == kResultOk, "embed working editor");
        frame.loop.pumpFor(190ms);

        using ButtonEvent = int(*)(Display*, unsigned, Bool, unsigned long);
        using Motion = int(*)(Display*, int, int, int, unsigned long);
        const auto mouseEvent = reinterpret_cast<ButtonEvent>(dlsym(xtst, "XTestFakeButtonEvent"));
        const auto keyEvent = reinterpret_cast<ButtonEvent>(dlsym(xtst, "XTestFakeKeyEvent"));
        const auto motion = reinterpret_cast<Motion>(dlsym(xtst, "XTestFakeMotionEvent"));
        require(mouseEvent && keyEvent && motion, "XTest input");

        const auto move = [&](int x, int y)
        {
            int rootX = 0, rootY = 0;
            Window child{};
            XTranslateCoordinates(display, window, DefaultRootWindow(display), x, y, &rootX, &rootY, &child);
            motion(display, DefaultScreen(display), rootX, rootY, CurrentTime);
            XSync(display, False);
            frame.loop.pumpFor(26ms);
        };
        const auto mouse = [&](unsigned which, bool down)
        {
            mouseEvent(display, which, down, CurrentTime);
            XSync(display, False);
            frame.loop.pumpFor(27ms);
        };
        const auto keyState = [&](KeySym which, bool down)
        {
            keyEvent(display, XKeysymToKeycode(display, which), down, CurrentTime);
            XSync(display, False);
            frame.loop.pumpFor(25ms);
        };
        const auto key = [&](KeySym k) { keyState(k, true); keyState(k, false); };
        const auto click = [&](int x, int y)
        {
            move(x, y);
            mouse(1, true);
            mouse(1, false);
        };
        const auto read=[&](std::string_view id)
        {
            Steinberg::Vst::ParamID hash=0;for(unsigned char c:id)hash=31u*hash+c;
            return controller.getParamNormalized(hash&0x7fffffffu);
        };
        const auto shot=[&](const ViewRect& rect,const char* name)
        {
            render();frame.loop.pumpFor(100ms);capture(display,window,rect,(path/name).c_str());
        };
        constexpr std::array<int,9> sceneNumbers{12,1,0,2,3,4,5,6,7};
        constexpr std::array<const char*,9> names{"Fixed_A","Fixed_B","Fixed_C","Multi_A","Multi_B","Multi_C","Single_A","Single_B","Single_C"};
        for(std::size_t i=0;i<sceneNumbers.size();++i)
        {
            scene(sceneNumbers[i]);
            frame.loop.pumpFor(110ms);
            const auto filename=std::string(names[i])+".ppm";
            shot(initial,filename.c_str());
        }
        click(493,497);
        render();
        frame.loop.pumpFor(200ms);
        click(493,497);
        shot(initial,"Sound_On_Sound_Spliced.ppm");
        click(567,497);

        scene(0);
        frame.loop.pumpFor(120ms);
        click(153,155);
        frame.loop.pumpFor(70ms);
        require(std::abs(read("machine")-.5)<1e-6,"machine selector edits native visible parameter");
        click(75,214);
        require(read("machine_mode")==0.f,"mode selector edits native parameter");
        const auto initialTime=read("time");
        move(112,392);mouse(1,true);move(112,349);mouse(1,false);
        require(read("time")>initialTime+.02,"rotary updates host parameter");
        click(380,497);
        require(read("bypass")==1.f,"bypass UI");
        click(930,496);
        frame.loop.pumpFor(120ms);
        ViewRect collapsed;
        require(view->getSize(&collapsed)==kResultOk&&collapsed.getHeight()<initial.getHeight(),"mechanics drawer collapses the live editor");
        shot(collapsed,"Mechanics_Collapsed.ppm");
        click(930,496);
        frame.loop.pumpFor(125ms);
        ViewRect expanded;
        require(view->getSize(&expanded)==kResultOk&&expanded.getHeight()==initial.getHeight(),"mechanics drawer reopens");
        ViewRect compact{0,0,795,507};
        require(view->checkSizeConstraint(&compact)==kResultOk&&frame.resizeView(view.get(),&compact)==kResultOk,"compact editor");
        scene(4);shot(compact,"Compact_Multi_C.ppm");
        ViewRect large{0,0,1325,845};
        require(view->checkSizeConstraint(&large)==kResultOk&&frame.resizeView(view.get(),&large)==kResultOk,"resized editor");
        scene(8);shot(large,"Large_Spring_Only.ppm");
        ViewRect doubleScale{0,0,2120,1352};
        require(view->checkSizeConstraint(&doubleScale)==kResultOk&&frame.resizeView(view.get(),&doubleScale)==kResultOk,
                "2x editor");
        scene(1);shot(doubleScale,"Double_Scale_Fixed_B.ppm");
        require(view->removed()==kResultOk,"detach native editor");
        view->setFrame(nullptr);
        std::cout<<"PASS Linux editor machine/mode switching, rotary, bypass, drawer, 0.75x to 2x resize, all nine actual states\n";
    }
    XDestroyWindow(display,window);
    XCloseDisplay(display);
    dlclose(xtst);
}
