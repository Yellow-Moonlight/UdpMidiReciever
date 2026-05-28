#include "plugin.hpp"
#include <thread>
#include <atomic>
#include <string>
#include <sstream>
#include <vector>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

struct UdpMidiReceiver : Module {
    enum ParamId { PARAMS_LEN };
    enum InputId { INPUTS_LEN };
    enum OutputId {
        VOCT_OUTPUT,   // 1V/Oct 음정
        GATE_OUTPUT,   // 건반 누름 (10V)
        VEL_OUTPUT,    // 벨로시티 (0-10V)
        CC_OUTPUT,     // 모듈레이션 등 CC 값 (0-10V)
        OUTPUTS_LEN
    };
    enum LightId { LIGHTS_LEN };

    std::thread networkThread;
    std::atomic<bool> running{false};
    int sockfd = -1;
    int port = 8000;
    
    std::atomic<float> targetPitch{0.f};
    std::atomic<float> targetGate{0.f};
    std::atomic<float> targetVel{0.f};
    std::atomic<float> targetCC{0.f};

    UdpMidiReceiver() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configOutput(VOCT_OUTPUT, "1V/Oct Pitch");
        configOutput(GATE_OUTPUT, "Gate");
        configOutput(VEL_OUTPUT, "Velocity");
        configOutput(CC_OUTPUT, "CC (Control Change)");

        startNetwork();
    }

    ~UdpMidiReceiver() {
        stopNetwork();
    }

    void startNetwork() {
        running = true;
        networkThread = std::thread(&UdpMidiReceiver::networkLoop, this);
    }

    void stopNetwork() {
        running = false;
        if (sockfd >= 0) {
            close(sockfd);
            sockfd = -1;
        }
        if (networkThread.joinable()) {
            networkThread.join();
        }
    }

    void changePort(int newPort) {
        if (port == newPort) return;
        port = newPort;
        stopNetwork();
        startNetwork();
    }

    json_t* dataToJson() override {
        json_t* rootJ = json_object();
        json_object_set_new(rootJ, "port", json_integer(port));
        return rootJ;
    }

    void dataFromJson(json_t* rootJ) override {
        json_t* portJ = json_object_get(rootJ, "port");
        if (portJ) {
            port = json_integer_value(portJ);
            stopNetwork();
            startNetwork();
        }
    }

    void networkLoop() {
        sockfd = socket(AF_INET, SOCK_DGRAM, 0);
        if (sockfd < 0) return;

        int opt = 1;
        setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        struct sockaddr_in servaddr;
        memset(&servaddr, 0, sizeof(servaddr));
        servaddr.sin_family = AF_INET;
        servaddr.sin_addr.s_addr = INADDR_ANY;
        servaddr.sin_port = htons(port); 

        if (bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr)) < 0) return; 

        char buffer[1024];
        while (running) {
            int n = recvfrom(sockfd, (char *)buffer, 1024, 0, nullptr, nullptr);
            if (n > 0 && running) {
                buffer[n] = '\0';
                std::string msg(buffer);
                std::stringstream ss(msg);
                std::string item;
                std::vector<int> midiData;
                
                while (std::getline(ss, item, ',') && midiData.size() < 3) {
                    try {
                        midiData.push_back(std::stoi(item));
                    } catch (...) {}
                }

                if (midiData.size() == 3) {
                    int statusByte = midiData[0];
                    int messageType = statusByte & 0xF0;
                    int data1 = clamp(midiData[1], 0, 127);
                    int data2 = clamp(midiData[2], 0, 127);

                    if (messageType == 0x90) {
                        if (data2 > 0) {
                            targetPitch.store((data1 - 60.f) / 12.f);
                            targetVel.store((data2 / 127.f) * 10.f);
                            targetGate.store(10.f);
                        } else {
                            targetGate.store(0.f);
                        }
                    }
                    else if (messageType == 0x80) {
                        targetGate.store(0.f);
                    }
                    else if (messageType == 0xB0) {
                        targetCC.store((data2 / 127.f) * 10.f);
                    }
                }
            }
        }
    }

    void process(const ProcessArgs& args) override {
        outputs[VOCT_OUTPUT].setVoltage(targetPitch.load());
        outputs[GATE_OUTPUT].setVoltage(targetGate.load());
        outputs[VEL_OUTPUT].setVoltage(targetVel.load());
        outputs[CC_OUTPUT].setVoltage(targetCC.load());
    }
};

struct PortTextField : ui::TextField {
    UdpMidiReceiver* module;
    PortTextField() { box.size.y = 24; }
    void onAction(const event::Action& e) override {
        ui::TextField::onAction(e);
        if (module) {
            try {
                int newPort = std::stoi(getText());
                if (newPort > 0 && newPort <= 65535) module->changePort(newPort);
            } catch (...) {}
        }
    }
};

struct PortMenuItem : MenuItem {
    UdpMidiReceiver* module;
    Menu* createChildMenu() override {
        Menu* menu = new Menu;
        PortTextField* textField = new PortTextField();
        textField->box.size.x = 100;
        textField->module = module;
        textField->setText(std::to_string(module->port));
        menu->addChild(textField);
        return menu;
    }
};

struct UdpMidiReceiverWidget : ModuleWidget {
    UdpMidiReceiverWidget(UdpMidiReceiver* module) {
        setModule(module);
        
        // 디자인 파일 이름도 변경된 것을 불러옵니다.
        setPanel(createPanel(asset::plugin(pluginInstance, "res/UdpMidiReceiver.svg")));

        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(20.32, 34.0)), module, UdpMidiReceiver::VOCT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(20.32, 54.0)), module, UdpMidiReceiver::GATE_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(20.32, 74.0)), module, UdpMidiReceiver::VEL_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(20.32, 94.0)), module, UdpMidiReceiver::CC_OUTPUT));
    }

    void appendContextMenu(Menu* menu) override {
        ModuleWidget::appendContextMenu(menu);
        UdpMidiReceiver* module = dynamic_cast<UdpMidiReceiver*>(this->module);
        if (!module) return;

        menu->addChild(new MenuSeparator);
        MenuLabel* portLabel = new MenuLabel;
        portLabel->text = "UDP Listen Port";
        menu->addChild(portLabel);

        PortMenuItem* portItem = new PortMenuItem;
        portItem->text = "Set Port Number...";
        portItem->rightText = RIGHT_ARROW;
        portItem->module = module;
        menu->addChild(portItem);
    }
};

Model* modelUdpMidiReceiver = createModel<UdpMidiReceiver, UdpMidiReceiverWidget>("UdpMidiReceiver");