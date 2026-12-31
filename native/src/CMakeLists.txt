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
