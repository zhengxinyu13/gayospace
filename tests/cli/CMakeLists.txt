# ---- CLI 单元测试（批次①起；链接 gayospace-cli-core 静态库）----
add_executable(gayospace-tests-cli
    test_cli_options.cpp
    test_send_codec.cpp
    test_capture_writer.cpp
    test_capture_session.cpp
    test_send_session.cpp
    test_format_open_error.cpp
    test_port_lister.cpp
    # R-169：FakeTransport 与 tests/unit 共用 tests/support/ 那一份（防两份漂移）；
    # 列进源列表是为 AUTOMOC 处理其 Q_OBJECT——缺了会 undefined reference metaObject（R-199）
    ${CMAKE_CURRENT_SOURCE_DIR}/../support/FakeTransport.h
)
target_include_directories(gayospace-tests-cli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../support)
target_link_libraries(gayospace-tests-cli PRIVATE gayospace-cli-core Catch2::Catch2WithMain)
catch_discover_tests(gayospace-tests-cli)
