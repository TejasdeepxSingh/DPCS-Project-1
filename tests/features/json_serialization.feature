Feature: JSON helper serialization and parsing
  The JSON helper utilities must correctly serialize and deserialize core data structures
  so that metrics and settings persist across sessions without loss of fidelity.

  Background:
    Given the test CLI binary has been built

  Scenario: Serialize a metric sample to JSON
    When I run the JSON helper CLI with arguments "metric-export"
    Then the command should succeed
  And the JSON output field "cpuTotalPercent" should equal 42.5
  And the JSON output field "processCount" should equal 123

  Scenario: Parse a metric sample from JSON
    Given a metric sample JSON file named "metric_sample.json" with contents:
      """
      {
        "timestamp": "2025-09-30T12:34:56.123Z",
        "cpuTotalPercent": 42.5,
        "numCores": 4,
        "cpuPerCorePercent": [15.0, 20.0, 25.0, 30.0],
        "memUsedBytes": 8589934592,
        "memTotalBytes": 17179869184,
        "memAvailableBytes": 8589934592,
        "pageFileUsedBytes": 2147483648,
        "pageFileTotalBytes": 4294967296,
        "diskReadBps": 524288,
        "diskWriteBps": 262144,
        "diskQueueLength": 3,
        "netUpBps": 65536,
        "netDownBps": 131072,
        "netConnectionCount": 12,
        "systemLoadPercent": 55.0,
        "processCount": 123,
        "threadCount": 456,
        "handleCount": 789
      }
      """
    When I run the JSON helper CLI with arguments "metric-parse metric_sample.json"
    Then the command should succeed
    And the output should contain "metric parse ok"
    And the output should contain "cpuTotalPercent=42.5"
    And the output should contain "processCount=123"

  Scenario: Validate a settings file
    Given a settings JSON file named "settings.json" with contents:
      """
      {
        "refreshIntervalMs": 750,
        "historyLength": 180,
        "maxProcessCount": 150,
        "lowResourceMode": true,
        "theme": "dark",
        "enableGraphs": true,
        "sortColumn": 2,
        "sortAscending": false,
        "showProtectedProcesses": true,
        "uiRefreshRate": 30,
        "logEnabled": true,
        "logPath": "C:/Temp/SysMon/logs",
        "maxLogFileSize": 10485760,
        "logRotationCount": 5,
        "autoSaveInterval": 60000,
        "enableDebugLogging": false,
        "enableSmoothingEMA": true,
        "smoothingAlpha": 0.25,
        "memoryThresholdWarning": 80.0,
        "cpuThresholdWarning": 85.0,
        "diskThresholdWarning": 90.0,
        "networkThresholdWarning": 75.0,
        "confirmProcessTermination": true,
        "enableProcessFiltering": true,
        "processTerminationTimeout": 5000,
        "enableAutoResourceManagement": true,
        "enablePerformanceProfiling": false,
        "cpuCoreCount": 0,
        "enableKeyboardShortcuts": true,
        "windowTitle": "System Resource Monitor",
        "enableSystemTrayIntegration": false
      }
      """
    When I run the JSON helper CLI with arguments "settings-validate settings.json"
    Then the command should succeed
    And the output should contain "settings valid"
    And the output should contain "lowResourceMode=true"
