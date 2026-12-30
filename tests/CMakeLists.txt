add_library(test_engine SHARED engine.cpp)
target_include_directories(test_engine PUBLIC ../src)
target_include_directories(test_engine SYSTEM PUBLIC ../SDK/inc)
target_compile_definitions(test_engine PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN PRIVATE PENG_BOY_ASSETS="${CMAKE_SOURCE_DIR}/packaging/assets")
add_executable(story campaign.cpp)
target_link_libraries(story PRIVATE trainer test_engine)
add_library(test_renderer SHARED renderer.cpp)
target_link_libraries(test_renderer PRIVATE test_engine)
add_dependencies(story test_renderer)
target_compile_definitions(story PRIVATE TEST_RENDERER=L"$<TARGET_FILE:test_renderer>" TEST_ENGINE=L"$<TARGET_FILE:test_engine>")
add_executable(bank bank.cpp)
target_link_libraries(bank PRIVATE trainer test_engine)
add_test(NAME bank_transfers COMMAND bank)
foreach(scene clothing_slots found_accessories wardrobe_removal take_off_outfit personal_vehicles partner_heat wanted_locks shared_effects training screenshot_keys keyboard_messages profiles travel_directions travel_landing saved_locations inventory inventory_removal first_person camera_recovery renderers vignette player_size reset_effects submenu_arrows live_locks whole_looks partial_looks legacy_looks body_presets character_bodies appearance repeated repeated_clothing player_world reserve_ammo rifle_throwable_ammo parachute economy_wardrobe balances menu menu_position menu_artwork mouse camera_mouse vehicle_actions vehicle_targeting vehicle_prompts hud_prompts vehicle_security event_vehicles auto_nitrous police_actions crime_reports streaming hair barber location_banner location_modes mod_shop fun_bullets bullet_multiplier face contours complexion)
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
