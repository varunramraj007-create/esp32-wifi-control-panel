# panel_core: plain C logic with no ESP-IDF calls, so the same code is unit-tested
# on your PC (see ../../tests) and used in the firmware.
idf_component_register(SRCS "src/form.c" "src/json_util.c" "src/validate.c"
                            "src/button_fsm.c" "src/led_curve.c"
                       INCLUDE_DIRS "include")
