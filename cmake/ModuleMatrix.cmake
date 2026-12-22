# Machine-readable copy of ARCHITECTURE.md §6.1. One entry per module; order = layer order.
# Changing a row needs an ADR and an update of §6.1 in the same change (§6.2 rule 5).
# Requires ms_matrix_entry from MsModule.cmake.

set(_ms_domain foundation midi design model registry layout)
set(_ms_logic mapping routing control_engine controls editing storage diagnostics)

ms_matrix_entry(foundation     LAYER domain            DEPENDS "")
ms_matrix_entry(midi           LAYER domain            DEPENDS foundation)
ms_matrix_entry(design         LAYER domain            DEPENDS foundation)
ms_matrix_entry(model          LAYER domain            DEPENDS foundation midi design)
ms_matrix_entry(registry       LAYER domain            DEPENDS foundation model)
ms_matrix_entry(layout         LAYER domain            DEPENDS foundation model)
ms_matrix_entry(mapping        LAYER application_logic DEPENDS foundation midi model registry)
ms_matrix_entry(routing        LAYER application_logic DEPENDS foundation midi model)
ms_matrix_entry(control_engine LAYER application_logic DEPENDS foundation midi model registry mapping)
ms_matrix_entry(controls       LAYER application_logic DEPENDS foundation model registry control_engine)
ms_matrix_entry(editing        LAYER application_logic DEPENDS foundation model registry layout)
ms_matrix_entry(storage        LAYER application_logic DEPENDS foundation midi design model registry
                               THIRD_PARTY_PRIVATE nlohmann_json::nlohmann_json)
ms_matrix_entry(diagnostics    LAYER application_logic DEPENDS foundation midi)
ms_matrix_entry(application    LAYER application_logic DEPENDS ${_ms_domain} ${_ms_logic})
ms_matrix_entry(presentation   LAYER presentation      DEPENDS ${_ms_domain} ${_ms_logic} application)
ms_matrix_entry(midi_juce      LAYER adapter           DEPENDS foundation midi routing
                               THIRD_PARTY ms_juce)
ms_matrix_entry(midi_host      LAYER adapter           DEPENDS foundation midi routing)
ms_matrix_entry(platform_apple LAYER adapter           DEPENDS foundation routing application storage
                               APPLE_FRAMEWORKS)
ms_matrix_entry(ui_juce        LAYER adapter           DEPENDS ${_ms_domain} ${_ms_logic} application presentation
                               THIRD_PARTY ms_juce)
ms_matrix_entry(app            LAYER composition       DEPENDS ${_ms_domain} ${_ms_logic} application presentation
                                                               midi_juce midi_host platform_apple ui_juce
                               THIRD_PARTY ms_juce THIRD_PARTY_PRIVATE ms_fonts)
