#pragma once

#include <stddef.h>

// Estado de la máquina en JSON para el dashboard (GET /api/status).
//
// Se construye solo con lecturas genéricas del núcleo (machine_get_param) y los
// nombres de las tablas de config/, sin acceder a los módulos:
//
// {"fw":"1.1.0-esp32","uptime":123,"state":"IDLE","fault":"NONE",
//  "clock":"2026-11-20 10:30:00" | null,
//  "recipe":{"id":0,"step":3} | null,
//  "motors":[{"id":0,"name":"MOTOR1","state":"IDLE","pos":0,"speed":800}],
//  "sensors":[{"id":0,"name":"LIMIT1","state":1,"value":1,"count":5,"unit":""}],
//  "outputs":[{"id":0,"name":"RELAY1","pwm":false,"state":0,"duty":50}],
//  "counters":[{"id":0,"input":1,"input_name":"SENS2","value":12,"running":true}],
//  "wifi":{"rssi":-61}}
//
// Devuelve la longitud escrita, o 0 si no cabe en `size` (buffer recomendado:
// STATUS_REPORT_MAX).

#define STATUS_REPORT_MAX 2048

size_t status_report_json(char *out, size_t size);
