add_library(test_engine SHARED engine.cpp)
target_include_directories(test_engine PRIVATE ../src)
target_include_directories(test_engine SYSTEM PRIVATE ../SDK/inc)
target_compile_definitions(test_engine PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
add_executable(story campaign.cpp)
target_link_libraries(story PRIVATE trainer test_engine)
foreach(scene clothing_slots wardrobe_removal take_off_outfit personal_vehicles partner_heat wanted_locks shared_effects screenshot_keys profiles travel_directions travel_landing saved_locations inventory inventory_removal camera_recovery vignette player_size reset_effects submenu_arrows whole_looks body_presets appearance repeated repeated_clothing player_world economy_wardrobe menu menu_position mouse camera_mouse vehicle_actions vehicle_targeting vehicle_security event_vehicles auto_nitrous police_actions streaming hair fun_bullets bullet_multiplier face contours complexion)
  add_test(NAME ${scene} COMMAND story ${scene})
endforeach()
find_program(PWSH pwsh REQUIRED)
add_test(NAME transfer COMMAND "${PWSH}" -NoProfile -NonInteractive -File "${CMAKE_CURRENT_SOURCE_DIR}/transfer.ps1"
  -GamePlugin $<TARGET_FILE:PengBoy> -ScratchRoot "${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME loader COMMAND vhsim $<TARGET_FILE:PengBoy>
  --key F2 --key 0x0D --key 0x1B --key F2 --ticks 2
  --expect "[PengBoy] ${PROJECT_VERSION} /" --expect "text: Story mode" --expect "text: Full health"
  --expect "text: GAME CHANGES OFF" --expect-not "native ENTITY::SET_ENTITY_HEALTH" --quiet)
add_test(NAME reserved_inputs COMMAND vhsim $<TARGET_FILE:PengBoy>
  --key F5 --key F3 --key F4 --key 0xC7 --key 0xCE --key 0xC3 --key 0xC0
  --expect-not "text: Story mode" --expect-not "called getPadState" --expect-not "called blockGameInput"
  --expect-not "called inputOwnerPush" --quiet)
