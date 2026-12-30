idf_component_register(
    SRCS "nvs_storage.c" "nvs_storage_vocab.c" "nvs_storage_ebook.c"
    INCLUDE_DIRS "include"
    REQUIRES nvs_flash cjson
    PRIV_REQUIRES pcf85263a
)
