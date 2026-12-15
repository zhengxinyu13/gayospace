# ---- GUI 单元测试（Qt Test，离屏运行）----
# 每个测试文件一个可执行文件：QTEST_MAIN 会各自生成 main()，合到一起会 LNK2005。
foreach(test_name theme settings layout credit port)
    add_executable(gayospace-tests-gui-${test_name} tst_${test_name}.cpp)
    target_link_libraries(gayospace-tests-gui-${test_name} PRIVATE
        gayospace_gui_ui Qt6::Widgets Qt6::Test)
    add_test(NAME gayospace-tests-gui-${test_name} COMMAND gayospace-tests-gui-${test_name})
    set_tests_properties(gayospace-tests-gui-${test_name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
