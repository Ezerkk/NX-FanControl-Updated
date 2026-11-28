#include "main_menu.hpp"
#include "select_menu.hpp"

static std::string formatCurvePoint(const TemperaturePoint &pt)
{
    return std::to_string(pt.temperature_c) + "°C" + ult::DIVIDER_SYMBOL + std::to_string((int)(pt.fanLevel_f * 100.0f + 0.5f)) + "%";
}

MainMenu::MainMenu()
{
    ReadConfigFile(&this->_fanCurveTable);

    // Initialize sensors
    InitializeSensors();

    // Initialize real-time temperature and fan speed labels
    this->_socTempLabel = new tsl::elm::ListItem("SOC Temp", "--°C");
    this->_fanSpeedLabel = new tsl::elm::ListItem("Fan Speed", "--%");

    this->_p0Label = new tsl::elm::ListItem("P0", formatCurvePoint(this->_fanCurveTable[0]));
    this->_p1Label = new tsl::elm::ListItem("P1", formatCurvePoint(this->_fanCurveTable[1]));
    this->_p2Label = new tsl::elm::ListItem("P2", formatCurvePoint(this->_fanCurveTable[2]));
    this->_p3Label = new tsl::elm::ListItem("P3", formatCurvePoint(this->_fanCurveTable[3]));
    this->_p4Label = new tsl::elm::ListItem("P4", formatCurvePoint(this->_fanCurveTable[4]));
    this->_p5Label = new tsl::elm::ListItem("P5", formatCurvePoint(this->_fanCurveTable[5]));
    this->_p6Label = new tsl::elm::ListItem("P6", formatCurvePoint(this->_fanCurveTable[6]));
    this->_p7Label = new tsl::elm::ListItem("P7", formatCurvePoint(this->_fanCurveTable[7]));
    this->_p8Label = new tsl::elm::ListItem("P8", formatCurvePoint(this->_fanCurveTable[8]));
    this->_p9Label = new tsl::elm::ListItem("P9", formatCurvePoint(this->_fanCurveTable[9]));

    this->_enabledBtn = new tsl::elm::ToggleListItem("Enabled", IsRunning() != 0);
}

MainMenu::~MainMenu()
{
    CloseSensors();
    if (this->_fanCurveTable != nullptr)
    {
        free(this->_fanCurveTable);
        this->_fanCurveTable = nullptr;
    }
}

tsl::elm::Element* MainMenu::createUI()
{
    this->_tableIsChanged = false;

    auto frame = new tsl::elm::OverlayFrame("NX-FanControl", "v" APP_VERSION " - " APP_AUTHOR);

    auto list = new tsl::elm::List();

    this->_enabledBtn->setStateChangedListener([this](bool state)
    {
        if (state)
        {
            CreateB2F();
            const NcmProgramLocation programLocation{
                .program_id = SysFanControlID,
                .storageID = NcmStorageId_None,
            };
            u64 pid = 0;
            pmshellLaunchProgram(0, &programLocation, &pid);
            return true;
        }
        else
        {
            RemoveB2F();
            pmshellTerminateProgram(SysFanControlID);
            return true;
        }
        return false;
    });
    list->addItem(this->_enabledBtn);

    // Real-time monitoring section
    list->addItem(new tsl::elm::CategoryHeader("Real-time Monitoring", true));
    list->addItem(this->_socTempLabel);
    list->addItem(this->_fanSpeedLabel);

    // 10-point fan curve section
    list->addItem(new tsl::elm::CategoryHeader("Fan Curve", true));

    tsl::elm::ListItem* pointLabels[FAN_CURVE_POINTS] = {
        this->_p0Label, this->_p1Label, this->_p2Label, this->_p3Label, this->_p4Label,
        this->_p5Label, this->_p6Label, this->_p7Label, this->_p8Label, this->_p9Label
    };

    for (int i = 0; i < FAN_CURVE_POINTS; i++)
    {
        pointLabels[i]->setClickListener([this, i](uint64_t keys)
        {
            if (keys & HidNpadButton_A)
            {
                tsl::changeTo<SelectMenu>(i, this->_fanCurveTable, &this->_tableIsChanged);
                return true;
            }
            return false;
        });
        list->addItem(pointLabels[i]);
    }

    frame->setContent(list);

    return frame;
}

void MainMenu::update()
{
    static u64 counter = 0;
    counter++;

    // Update readings every 12 frames (~0.2s at 60 FPS)
    if (counter % 12 == 0) {
        float socTemp = GetSOCTemperature();
        if (socTemp >= 0.0f) {
            this->_socTempLabel->setValue(std::to_string((int)(socTemp + 0.5f)) + "°C");
        } else {
            this->_socTempLabel->setValue("Error");
        }

        float fanSpeed = GetFanSpeed();
        if (fanSpeed >= 0.0f) {
            this->_fanSpeedLabel->setValue(std::to_string((int)(fanSpeed + 0.5f)) + "%");
        } else {
            this->_fanSpeedLabel->setValue("Error");
        }
    }

    if (this->_tableIsChanged)
    {
        this->_p0Label->setValue(formatCurvePoint(this->_fanCurveTable[0]));
        this->_p1Label->setValue(formatCurvePoint(this->_fanCurveTable[1]));
        this->_p2Label->setValue(formatCurvePoint(this->_fanCurveTable[2]));
        this->_p3Label->setValue(formatCurvePoint(this->_fanCurveTable[3]));
        this->_p4Label->setValue(formatCurvePoint(this->_fanCurveTable[4]));
        this->_p5Label->setValue(formatCurvePoint(this->_fanCurveTable[5]));
        this->_p6Label->setValue(formatCurvePoint(this->_fanCurveTable[6]));
        this->_p7Label->setValue(formatCurvePoint(this->_fanCurveTable[7]));
        this->_p8Label->setValue(formatCurvePoint(this->_fanCurveTable[8]));
        this->_p9Label->setValue(formatCurvePoint(this->_fanCurveTable[9]));

        this->_tableIsChanged = false;
    }
}
