/*
 * PerPetro-XIAO — serial console (USB port of the XIAO, any serial terminal at any baud).
 *
 *   help                       list commands
 *   play <name>                run a movement: goodboy sit lie stretch walk dance stand back
 *                              left right hello shake bow wiggle sleep party pushups happy
 *                              playdead scratch march rock spin ack
 *   stop                       abort and stand up carefully
 *   pose <fl> <fr> <bl> <br>   move carefully to a pose (logical degrees, 90 = straight down)
 *   status                     posture, pose, pulses, voice state, mic level
 *   mic [seconds]              print the microphone level every second
 *   cfg                        show all settings
 *   set <key> <value>          change a setting (see `cfg`), e.g. `set center_fl 1512`
 *   save | defaults            store settings in flash | restore factory values (not saved)
 *   reboot
 */
#include "console_cmds.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_console.h"
#include "esp_log.h"
#include "esp_system.h"

#include "commands.h"
#include "motion.h"
#include "settings.h"
#include "voice.h"

static const char *TAG = "console";

static void print_result(motion_result_t r)
{
    if (r == MOTION_BUSY) {
        printf("busy: wait until the current movement ends (or `stop`)\n");
    } else if (r == MOTION_INVALID) {
        printf("invalid command\n");
    }
}

static int cmd_play(int argc, char **argv)
{
    if (argc != 2) {
        printf("usage: play <goodboy|sit|lie|stretch|walk|dance|stand|back|left|right|hello|shake|bow|wiggle|sleep|"
               "party|pushups|happy|playdead|scratch|march|rock|spin|ack>\n");
        return 1;
    }
    cmd_t c = cmd_from_name(argv[1]);
    if (c == CMD_NONE) {
        printf("unknown movement '%s'\n", argv[1]);
        return 1;
    }
    print_result(motion_request(c));
    return 0;
}

static int cmd_stop(int argc, char **argv)
{
    motion_stop();
    return 0;
}

static int cmd_pose(int argc, char **argv)
{
    if (argc != 5) {
        printf("usage: pose <fl> <fr> <bl> <br>   (degrees, 90 = straight down, >90 = forward)\n");
        return 1;
    }
    pose_t p = POSE(atof(argv[1]), atof(argv[2]), atof(argv[3]), atof(argv[4]));
    print_result(motion_request_pose(p));
    return 0;
}

static int cmd_status(int argc, char **argv)
{
    motion_print_status();
    voice_print_status();
    return 0;
}

static int cmd_mic(int argc, char **argv)
{
    int s = argc > 1 ? atoi(argv[1]) : 5;
    voice_print_levels(s < 1 ? 1 : (s > 60 ? 60 : s));
    return 0;
}

static int cmd_cfg(int argc, char **argv)
{
    settings_print();
    return 0;
}

static int cmd_set(int argc, char **argv)
{
    if (argc != 3) {
        printf("usage: set <key> <value>   (keys: see `cfg`)\n");
        return 1;
    }
    esp_err_t err = settings_set(argv[1], argv[2]);
    if (err == ESP_ERR_NOT_FOUND) {
        printf("unknown key '%s'\n", argv[1]);
    } else if (err != ESP_OK) {
        printf("value out of range\n");
    } else {
        printf("ok (use `save` to keep it after reboot)\n");
    }
    return err == ESP_OK ? 0 : 1;
}

static int cmd_save(int argc, char **argv)
{
    esp_err_t err = settings_save();
    printf("%s\n", err == ESP_OK ? "saved" : esp_err_to_name(err));
    return 0;
}

static int cmd_defaults(int argc, char **argv)
{
    settings_defaults(&g_cfg);
    printf("factory values restored (not saved yet)\n");
    return 0;
}

static int cmd_reboot(int argc, char **argv)
{
    esp_restart();
    return 0;
}

void console_start(void)
{
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t rc = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    rc.prompt = "perpetro>";
    rc.max_cmdline_length = 128;
    esp_console_dev_usb_serial_jtag_config_t hw = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    esp_err_t err = esp_console_new_repl_usb_serial_jtag(&hw, &rc, &repl);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "console unavailable: %s", esp_err_to_name(err));
        return;
    }

    const esp_console_cmd_t cmds[] = {
        {.command = "play", .help = "run a movement: play <name>", .func = cmd_play},
        {.command = "stop", .help = "abort and stand up carefully", .func = cmd_stop},
        {.command = "pose", .help = "pose <fl> <fr> <bl> <br> (deg)", .func = cmd_pose},
        {.command = "status", .help = "robot and voice status", .func = cmd_status},
        {.command = "mic", .help = "mic [seconds]: microphone level", .func = cmd_mic},
        {.command = "cfg", .help = "show settings", .func = cmd_cfg},
        {.command = "set", .help = "set <key> <value>", .func = cmd_set},
        {.command = "save", .help = "store settings in flash", .func = cmd_save},
        {.command = "defaults", .help = "restore factory settings (not saved)", .func = cmd_defaults},
        {.command = "reboot", .help = "restart", .func = cmd_reboot},
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&cmds[i]));
    }
    esp_console_register_help_command();
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
}
