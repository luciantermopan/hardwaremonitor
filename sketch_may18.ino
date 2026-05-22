#include <lvgl.h>
#include <TFT_eSPI.h>

int cpuTemp=0, cpuLoad=0, cpuFan=0, gpuTemp=0, gpuLoad=0, gpuFan=0;
int fps=0;

const int backlightPin = 32;  // GPIO32 (PWM capable)
int pwmChannel = -1;          // LEDC channel (0-15)

int brightnessValue = 0;      // 0-255 for analogWrite
int userInput = 5; // defaults to 5

TFT_eSPI tft = TFT_eSPI();

/* Display resolution */
static const uint16_t screenWidth  = 320;
static const uint16_t screenHeight = 240;

/* LVGL buffer (1/10 screen) */
static uint16_t buf[screenWidth * 10];

/* LVGL display object */
lv_display_t *disp;

/* LVGL Fonts */
LV_FONT_DECLARE(lv_font_montserrat_18);
LV_FONT_DECLARE(lv_font_montserrat_22);

unsigned long lastUpdate = 0;

/* Display flush callback */
void my_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;

    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t*)px_map, w * h, true);
    tft.endWrite();

    lv_display_flush_ready(disp);
}

/* Create/update GUI — clears old screen before redrawing */
void create_gui(int cpu_temp, int cpu_load, int cpu_fan, int gpu_temp, int gpu_load, int gpu_fan, int fps_)
{
    /* FIX: delete all children of the active screen so old labels are gone */
    lv_obj_clean(lv_screen_active());

    lv_obj_t *scr = lv_screen_active();
    char line[256];

    // ---- Title ----
    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "HW Monitor");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_22, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 5);

    // ---- CPU Row ----
    /* FIX: removed the backslash before '%' — it is not an escape sequence in C,
       and some compilers warn or misbehave. Use %% inside printf/sprintf to print
       a literal '%', or just use '%' directly in a string literal. */
    snprintf(line, sizeof(line), "CPU: %d\xC2\xB0""C  %d%%  %d RPM", cpu_temp, cpu_load, cpu_fan);
    lv_obj_t *cpu_label = lv_label_create(scr);
    lv_label_set_text(cpu_label, line);
    lv_obj_set_style_text_font(cpu_label, &lv_font_montserrat_18, 0);
    lv_obj_align(cpu_label, LV_ALIGN_TOP_LEFT, 5, 40);

    // ---- GPU Row ----
    snprintf(line, sizeof(line), "GPU: %d\xC2\xB0""C  %d%%  %d RPM", gpu_temp, gpu_load, gpu_fan);
    lv_obj_t *gpu_label = lv_label_create(scr);
    lv_label_set_text(gpu_label, line);
    lv_obj_set_style_text_font(gpu_label, &lv_font_montserrat_18, 0);
    lv_obj_align(gpu_label, LV_ALIGN_TOP_LEFT, 5, 80);

    // ---- FPS & RAM Row ----
    snprintf(line, sizeof(line), "FPS:  %d     RAM: 12.6GB", fps_);
    lv_obj_t *perf_label = lv_label_create(scr);
    lv_label_set_text(perf_label, line);
    lv_obj_set_style_text_font(perf_label, &lv_font_montserrat_18, 0);
    lv_obj_align(perf_label, LV_ALIGN_TOP_LEFT, 5, 120);
}

uint32_t my_tick() 
{
    return millis();
}

void setBrightness(int level)
{
    brightnessValue = map(level, 1, 10, 0, 255);
    ledcWrite(backlightPin, brightnessValue);
}

/* Setup */
void setup()
{
    Serial.begin(9600);

    lv_init();
    lv_tick_set_cb(my_tick);

    tft.begin();
    tft.setRotation(1);

    /* Create LVGL display */
    disp = lv_display_create(screenWidth, screenHeight);

    /* Set buffer (size must be in bytes) */
    lv_display_set_buffers(
        disp,
        buf,
        NULL,
        sizeof(buf),
        LV_DISPLAY_RENDER_MODE_PARTIAL
    );

    /* Set flush callback */
    lv_display_set_flush_cb(disp, my_flush_cb);

    create_gui(0, 0, 0, 0, 0, 0, 0);

    /* Configure PWM backlight */
    ledcAttach(backlightPin, 5000, 8);
    setBrightness(userInput);
}

/* Loop */
void loop()
{
    if (Serial.available() > 0)
    {
        String data = Serial.readStringUntil('^');
        if (data.length() > 0)
        {
            Serial.println(data);
            // brightness up
            if(data == "CMD:BRIGHT+")
            {
                if(userInput+1 <= 10)
                {
                    userInput++;
                    Serial.print("Bright lev is "); // tbd
                    Serial.println(userInput);
                    if(1<=userInput && userInput<=10) // fail safe
                        setBrightness(userInput);
                }
            }
            // brightness down
            else if(data == "CMD:BRIGHT-")
            {
                // minimum must be 1
                if(userInput-1 >= 1)
                {
                    userInput--;
                    Serial.print("Bright lev is "); // to be disabled
                    Serial.println(userInput);
                    if(1<=userInput && userInput<=10) // fail safe
                        setBrightness(userInput);
                }
            }
            // information display
            else
            {
                char buffer[100];
                data.toCharArray(buffer, sizeof(buffer));
                int parsed = sscanf(buffer, "%d\\%d\\%d\\%d\\%d\\%d\\%d",
                                    &cpuTemp, &cpuLoad, &cpuFan,
                                    &gpuTemp, &gpuLoad, &gpuFan,
                                    &fps);

                if (parsed == 6)
                {
                    create_gui(cpuTemp, cpuLoad, cpuFan, gpuTemp, gpuLoad, gpuFan, fps);
                }
            }
        }

        /* Drain any leftover bytes */
        while (Serial.available() > 0)
        {
            Serial.read();
        }
    }

    lv_timer_handler();
    // delay(5); 

    if (millis() - lastUpdate > 16)
    {
        lastUpdate = millis();
    }
}
