# 依存の向き: 下のものほど、上のものを使う
thaleia_add_unit(support
  SOURCES collation.cpp environment.cpp json_shape.cpp number.cpp
  LINK portus::portus portus::web Lapilli::core)
thaleia_add_unit(text SOURCES normalize.cpp LINK thaleia_support)
thaleia_add_unit(runtime SOURCES config.cpp LINK thaleia_support)
thaleia_add_unit(store SOURCES json_file.cpp LINK thaleia_support)
thaleia_add_unit(initiative SOURCES store.cpp types.cpp LINK thaleia_runtime thaleia_store)
thaleia_add_unit(llm SOURCES claude.cpp LINK thaleia_support Lapilli::one_shot)
thaleia_add_unit(clients
  SOURCES anatomia.cpp augur.cpp discutere.cpp genius.cpp http_access.cpp ludus.cpp praeforma.cpp
  LINK thaleia_support)
thaleia_add_unit(links SOURCES deeplink.cpp worklist.cpp LINK thaleia_clients)
thaleia_add_unit(trace SOURCES trace.cpp LINK thaleia_clients thaleia_text)
thaleia_add_unit(unified SOURCES unified.cpp LINK thaleia_trace)
thaleia_add_unit(evaluators
  SOURCES ai_feasibility.cpp axis.cpp cost.cpp degrade_risk.cpp discussion/engine.cpp
          discussion/persona_score.cpp discussion/quadrant.cpp domain.cpp pipeline.cpp
          project_facts.cpp targets.cpp ux.cpp
          ../aggregate/verdict.cpp ../rules/banality.cpp ../rules/defer.cpp
  LINK thaleia_initiative thaleia_links thaleia_llm thaleia_text)
thaleia_add_unit(screens
  SOURCES charts.cpp detail_screen.cpp list_screen.cpp page.cpp unified_screen.cpp
  LINK thaleia_evaluators)
thaleia_embed_text(thaleia_screens style_css "${CMAKE_CURRENT_SOURCE_DIR}/screens/web/style.css")
thaleia_embed_text(thaleia_screens unified_css "${CMAKE_CURRENT_SOURCE_DIR}/screens/web/unified.css")
thaleia_embed_text(thaleia_screens app_js "${CMAKE_CURRENT_SOURCE_DIR}/screens/web/app.js")
thaleia_add_unit(routes
  SOURCES code_views.cpp initiatives.cpp pages.cpp reply.cpp server.cpp
  LINK thaleia_screens thaleia_unified)

add_executable(thaleia_server app/main.cpp)
set_target_properties(thaleia_server PROPERTIES OUTPUT_NAME thaleia-server)
thaleia_configure(thaleia_server)
target_link_libraries(thaleia_server PRIVATE thaleia_routes)
if(WIN32)
  target_sources(thaleia_server PRIVATE app/windows/utf8_code_page.manifest)
endif()
