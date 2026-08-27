# Document Consolidation Index

**Date:** 2026-08-27  
**Purpose:** Maps every original document to its consolidated destination and archival status.

---

## Consolidated Documents

| # | Document | Purpose | Source Count |
|---|---|---|---|
| 1 | `V1_Research_Paper.md` | System concept, mesh protocol, FADCR, simulation, research | 18 sources |
| 2 | `V2_Technical_Design_Report.md` | Firmware, pin maps, interfaces, telemetry, security | 24 sources |
| 3 | `V3_Hardware_Manufacturing_Package.md` | Procurement, PCB, wiring, assembly, power | 28 sources |
| 4 | `V4_Verification_Validation_Report.md` | Audits, tests, certifications, readiness | 32 sources |

---

## File Classification

### Core Documentation (Active, in consolidated docs)

| File | Consolidated Into | Section |
|---|---|---|
| `architecture.md` | V1_Research_Paper | §2 System Architecture |
| `MESH_PROTOCOL.md` | V1_Research_Paper | §3 Mesh Protocol |
| `NODE_STATE_MACHINE.md` | V1_Research_Paper | §11 State Machine |
| `FADCR_FIRMWARE_REPORT.md` | V1_Research_Paper | §4.7–4.8 |
| `FADCR_FORWARDING_INTEGRATION_PLAN.md` | V1_Research_Paper | §4.5 |
| `FADCR_TRACEABILITY.md` | V1_Research_Paper | §4.2–4.4 |
| `LINK_ADAPTATION_REPORT.md` | V1_Research_Paper | §5 |
| `MESH_SECURITY_REPORT.md` | V1_Research_Paper | §6 |
| `SIMULATION_COMPARISON_REPORT.md` | V1_Research_Paper | §7–8 |
| `STRESS_TEST_REPORT.md` | V1_Research_Paper | §9 |
| `ANCHOR_AND_TETHER_DESIGN.md` | V1_Research_Paper | §10.3–10.4 |
| `BUOYANCY_SURVIVAL_ANALYSIS.md` | V1_Research_Paper | §10.1–10.2 |
| `RESEARCH_VALIDATION_PLAN.md` | V1_Research_Paper | §12 |
| `FIRMWARE_ARCHITECTURE_V1.md` | V2_Technical_Design | §1–2 |
| `V1_FIRMWARE_INTERFACE_SPECIFICATION.md` | V2_Technical_Design | §2, §6–7 |
| `V1_FINAL_GPIO_MAP.md` | V2_Technical_Design | §3 |
| `V1_GPS_INTERFACE_FINAL.md` | V2_Technical_Design | §19 |
| `V1_JSN_INTERFACE_FINAL.md` | V2_Technical_Design | §18 |
| `TELEMETRY_PIPELINE_AUDIT.md` | V2_Technical_Design | §8 |
| `TELEMETRY_TRACEABILITY_MATRIX.md` | V2_Technical_Design | §9 |
| `SENSOR_STACK_COMPLETION_REPORT.md` | V2_Technical_Design | §7 |
| `OTA_UPDATE_STRATEGY.md` | V2_Technical_Design | §16 |
| `PIN_ASSIGNMENT_VALIDATION.md` | V2_Technical_Design | §3.3 |
| `HARDWARE_INTEGRATION_PACKAGE_V1.md` | V3_Hardware_Package | §3–6 |
| `V1_SCHEMATIC_CAPTURE_PACKAGE.md` | V3_Hardware_Package | §7 |
| `V1_Schematic_Requirements.md` | V3_Hardware_Package | §7.1–7.4 |
| `V1_PROCUREMENT_PACKAGE.md` | V3_Hardware_Package | §6 |
| `V1_PROCUREMENT_LOCK.md` | V3_Hardware_Package | §13 |
| `V1_BUILD_READY_PACKAGE.md` | V3_Hardware_Package | §3, §5 |
| `V1_PROTOTYPE_ASSEMBLY_PACKAGE.md` | V3_Hardware_Package | §9 |
| `V1_PCB_PREPARATION_PACKAGE.md` | V3_Hardware_Package | §8 |
| `V1_HARDWARE_PURCHASE_AUTHORIZATION.md` | V3_Hardware_Package | §14 |
| `WIRING_DOCUMENTATION_V1.md` | V3_Hardware_Package | §5 |
| `POWER_ANALYSIS_V1.md` | V3_Hardware_Package | §11 |
| `BRING_UP_PROCEDURE_V1.md` | V3_Hardware_Package | §10 |
| `V1_POWER_PATH_FINAL.md` | V3_Hardware_Package | §4 |
| `ASSEMBLY_GUIDE_V1.md` | V3_Hardware_Package | §9.1–9.3 |
| `V1_HARDWARE_ARCHITECTURE.md` | V3_Hardware_Package | §2 |
| `PCB_DESIGN_REPORT.md` | V3_Hardware_Package | §8.1–8.6 |
| `AUDIT_FINAL.md` | V4_Verification | §4 |
| `FINAL_AUDIT_SUMMARY.md` | V4_Verification | §4, §12 |
| `FINAL_ENGINEERING_LOCK_CERTIFICATE.md` | V4_Verification | §13 |
| `FINAL_PRE_PROCUREMENT_AUDIT.md` | V4_Verification | §2, §3 |
| `HARDWARE_FREEZE_CONSISTENCY_AUDIT.md` | V4_Verification | §2 |
| `HARDWARE_FREEZE_REVIEW.md` | V4_Verification | §2 |
| `REPRODUCIBILITY_AUDIT.md` | V4_Verification | §6.2 |
| `TEST_PLAN_V1.md` | V4_Verification | §11 |
| `SUPERSEDED_ARCHITECTURE_INDEX.md` | V4_Verification | §2.3 |

### Supporting Documentation (Absorbed, unique info preserved)

| File | Consolidated Into | Notes |
|---|---|---|
| `SENSOR_IMPLEMENTATION_REPORT.md` | V2_Technical_Design | §7.2–7.4 |
| `SENSOR_DRIVER_READINESS.md` | V2_Technical_Design | §7 |
| `SENSOR_INTEGRATION_DISCOVERY.md` | V2_Technical_Design | §2.1 |
| `SECURITY_GAP_REPORT.md` | V2_Technical_Design | §14 |
| `ASSET_PROTECTION_THREAT_MODEL.md` | V2_Technical_Design | §17 |
| `ASSET_PROTECTION_TEST_PLAN.md` | V2_Technical_Design | §17.2 |
| `V1_FIELD_PROTOTYPE_HARDWARE.md` | V3_Hardware_Package | §2.3 (historical) |
| `FINAL_PROCUREMENT_PACKAGE.md` | V3_Hardware_Package | §6 |
| `PCB_CERTIFICATION_REPORT.md` | V3_Hardware_Package | §8 |
| `PCB_INPUT_VALIDATION.md` | V3_Hardware_Package | §7 |
| `PCB_READINESS_AUDIT.md` | V3_Hardware_Package | §8 |
| `HARDWARE_INTEGRATION_GUIDE.md` | V3_Hardware_Package | §2–5 (superseded) |
| `FINAL_ENGINEERING_AUDIT.md` | V4_Verification | §12 |
| `FINAL_READINESS_REPORT.md` | V4_Verification | §12 |
| `HARDWARE_GO_NO_GO_REPORT.md` | V4_Verification | §12.1 |
| `HARDWARE_VERIFICATION_REPORT.md` | V4_Verification | §12.1 |
| `REPOSITORY_CERTIFICATION.md` | V4_Verification | §12.4 |
| `TEST_CERTIFICATION.md` | V4_Verification | §11 |
| `TEST_COVERAGE_AUDIT.md` | V4_Verification | §11 |
| `TEST_COVERAGE_REPORT.md` | V4_Verification | §11 |
| `FADCR_FIRMWARE_REPORT.md` | V4_Verification | §5.4 |
| `FADCR_TRACEABILITY.md` | V4_Verification | §5.4 |
| `LINK_ADAPTATION_REPORT.md` | V4_Verification | §5.5 |
| `MESH_SECURITY_REPORT.md` | V4_Verification | §7 |
| `SENSOR_STACK_COMPLETION_REPORT.md` | V4_Verification | §9 |
| `TELEMETRY_PIPELINE_AUDIT.md` | V4_Verification | §8 |
| `TELEMETRY_TRACEABILITY_MATRIX.md` | V4_Verification | §8.2 |
| `SIMULATION_VALIDATION_REPORT.md` | V4_Verification | §6 |
| `SIMULATION_COMPARISON_REPORT.md` | V4_Verification | §6.4 |
| `STRESS_TEST_REPORT.md` | V4_Verification | §6.4 |
| `PROTOTYPE_FABRICATION_CERTIFICATE.md` | V4_Verification | §13 |

### Duplicate/Overlap Documentation (Fully absorbed)

| File | Consolidated Into | Overlap |
|---|---|---|
| `CONTRADICTION_REPORT.md` | V4_Verification | Audit trail |
| `BLOCKER_STATUS_MATRIX.md` | V4_Verification | Issue tracking |
| `BLOCKING_ISSUES.md` | V4_Verification | Issue tracking |
| `CERTIFICATION_CONTRADICTIONS.md` | V4_Verification | Audit trail |
| `CRITICAL_ISSUES_BEFORE_HARDWARE_PURCHASE.md` | V4_Verification | Issue tracking |
| `P0_P1_RESOLUTION_REPORT.md` | V4_Verification | Issue tracking |
| `SCHEMATIC_BLOCKERS.md` | V4_Verification | Issue tracking |
| `POWER_BUDGET_REVIEW.md` | V4_Verification | Audit trail |
| `PRE_FABRICATION_FAILURE_ANALYSIS.md` | V4_Verification | Risk analysis |
| `MANUFACTURING_READINESS.md` | V4_Verification | Readiness |
| `MESH_READINESS_REPORT.md` | V1_Research_Paper | Conclusions |
| `NEXT_30_DAYS_EXECUTION_PLAN.md` | — | Planning (archived) |
| `DEPLOYMENT_ROADMAP.md` | V1_Research_Paper | §14.3 |
| `roadmap.md` | V1_Research_Paper | §14.3 |
| `REPOSITORY_INVENTORY.md` | V4_Verification | §12.4 |

### Historical Documentation (Archived)

| File | Archive Location | Notes |
|---|---|---|
| `REPOSITORY_TRUTH_REPORT.md` | `archive/historical_v0/` | V0 snapshot, superseded |
| `HARDWARE_SOFTWARE_GAP_ANALYSIS.md` | `archive/historical_v0/` | V0 snapshot, superseded |
| `TARGET_ARCHITECTURE_AUDIT.md` | `archive/historical_v0/` | V0 snapshot, superseded |
| `SIMULATION_VALIDATION_REPORT.md` | `archive/historical_v0/` | Historical, regenerated |
| `V1_FIELD_PROTOTYPE_HARDWARE.md` | `archive/historical_v0/` | Pole-prototype variant |
| `RELEASE_v1.0_FREEZE.md` | `archive/phase_reports/` | Release milestone |
| `V1_BENCH_PROTOTYPE_PLAN.md` | `archive/phase_reports/` | Planning doc |
| `V1_PCB_REQUIREMENTS.md` | `archive/phase_reports/` | Requirements only |

### Hardware Subdirectory (Legacy V0 — archived)

| File | Archive Location | Notes |
|---|---|---|
| `hardware/01_final_hardware_architecture.md` | `archive/legacy_architecture/` | ESP32-S3 + SX1262 |
| `hardware/02_bill_of_materials.md` | `archive/legacy_architecture/` | $85.50/node BOM |
| `hardware/03_pcb_block_diagram.md` | `archive/legacy_architecture/` | Old block diagram |
| `hardware/04_power_architecture.md` | `archive/legacy_architecture/` | TPS61023 + LiFePO4 |
| `hardware/05_solar_sizing.md` | `archive/legacy_architecture/` | Old solar sizing |
| `hardware/06_battery_life.md` | `archive/legacy_architecture/` | Old battery analysis |
| `hardware/07_charging_architecture.md` | `archive/legacy_architecture/` | CN3152 charger |
| `hardware/08_protection_circuitry.md` | `archive/legacy_architecture/` | Old protection |
| `hardware/09_waterproofing.md` | `archive/legacy_architecture/` | Enclosure design |
| `hardware/10_corrosion_mitigation.md` | `archive/legacy_architecture/` | Environmental |
| `hardware/11_mechanical_enclosure.md` | `archive/legacy_architecture/` | Enclosure |
| `hardware/12_sensor_mounting.md` | `archive/legacy_architecture/` | Mounting |
| `hardware/13_manufacturing_plan.md` | `archive/legacy_architecture/` | Manufacturing |
| `hardware/14_cost_optimization.md` | `archive/legacy_architecture/` | Cost |
| `hardware/ASSEMBLY_GUIDE.md` | `archive/legacy_architecture/` | Old assembly |
| `hardware/BOM_FINAL.md` | `archive/legacy_architecture/` | Old BOM |
| `hardware/FIRST_FIELD_TEST_CHECKLIST.md` | `archive/legacy_architecture/` | Checklist |
| `hardware/FIRST_POWER_ON_CHECKLIST.md` | `archive/legacy_architecture/` | Checklist |
| `hardware/PIN_MAPPING.md` | `archive/legacy_architecture/` | Old pin map |
| `hardware/PROCUREMENT_GUIDE.md` | `archive/legacy_architecture/` | Old procurement |
| `hardware/README.md` | `archive/legacy_architecture/` | Index |
| `hardware/SENSOR_CALIBRATION_GUIDE.md` | `archive/legacy_architecture/` | Calibration |
| `hardware/WIRING_DIAGRAMS.md` | `archive/legacy_architecture/` | Old wiring |

---

## Active Documents (After Consolidation)

| # | Document | Purpose |
|---|---|---|
| 1 | `V1_Research_Paper.md` | Research & simulation reference |
| 2 | `V2_Technical_Design_Report.md` | Firmware & integration reference |
| 3 | `V3_Hardware_Manufacturing_Package.md` | Hardware & procurement reference |
| 4 | `V4_Verification_Validation_Report.md` | Evidence & readiness reference |
| 5 | `README.md` | Repository overview |
| 6 | `DOCUMENT_CONSOLIDATION_INDEX.md` | This file |

---

## Archive Structure

```
docs/archive/
├── audits/                    # Intermediate audit documents
├── readiness/                 # Readiness assessments
├── certifications/            # Certification reports
├── freeze_reviews/            # Hardware freeze decisions
├── procurement_gates/         # Procurement gate reviews
├── historical_v0/             # V0-era documents
├── legacy_architecture/       # Old hardware/ directory files
└── phase_reports/             # Phase-specific reports
```

---

*All original files preserved. No files deleted.*
