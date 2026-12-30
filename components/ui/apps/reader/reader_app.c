#include "reader_app.h"

#include "ebook_reader.h"
#include "ui_app_host.h"

static const ui_app_desc_t s_reader_app = {
    .name = "reader",
    .keys = UI_APP_KEYS_TAKEOVER,
    .keep_screen = true,
    .center_on_press = false,
    .on_leave = ebook_reader_leave,
    .on_left = ebook_reader_handle_left,
    .on_right = ebook_reader_handle_right,
    .on_center = ebook_reader_handle_center,
};

void reader_app_open(void)
{
    ebook_reader_open();
    ui_app_open(&s_reader_app, ebook_reader_get_screen());
}
