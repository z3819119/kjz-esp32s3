idf_component_register(
    SRCS "cJSON.c"  # cJSON 源文件（确保文件名与实际一致）
    INCLUDE_DIRS "."  # 头文件目录（cJSON.h 所在路径）
    REQUIRES  # 若有依赖其他组件，在此添加（cJSON 通常无依赖）
)