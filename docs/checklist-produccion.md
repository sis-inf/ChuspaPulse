# Checklist de Producción

Lista de verificación accionable antes de desplegar ChuspaPulse en un servidor real.
Revisa cada ítem y márcalo antes de exponer el agente en producción.

> **Nota:** La autenticación por API key, TLS, CORS y otras funciones descritas en la documentación están previstas y aún no están implementadas. Este checklist solo incluye acciones que la versión actual soporta; el estado de cada función se sigue en el [roadmap](roadmap.md#funciones-previstas-no-implementadas).

---

## 🔑 Autenticación y acceso

El agente no incluye autenticación en sus endpoints HTTP (la API key está prevista, no implementada). Hasta entonces, el acceso se controla a nivel de red:

- [ ] El agente escucha solo en `127.0.0.1` si no necesita acceso remoto.
- [ ] Si necesita acceso remoto, el acceso pasa por un proxy reverso o una VPN que aporte autenticación.
- [ ] Ningún endpoint del agente queda expuesto directamente a internet público.

> Ver: [docs/seguridad-checklist.md](seguridad-checklist.md)

---

## 🔒 Cifrado (TLS)

ChuspaPulse atiende solo HTTP plano (TLS está previsto, no implementado). Para cifrar el tráfico se termina TLS en un proxy reverso delante del agente:

- [ ] Si el agente es accesible fuera de localhost, el tráfico pasa por un proxy reverso con TLS.
- [ ] El certificado del proxy es válido y no está vencido.
- [ ] El agente solo es alcanzable a través del proxy (no acepta conexiones externas directas).

```toml
[http]
host = "127.0.0.1"
puerto = 8080
```

> Ver: [docs/seguridad-checklist.md](seguridad-checklist.md)

---

## 🗄️ Base de datos

No existe una opción de retención configurable (está prevista, no implementada), así que el tamaño de la base se vigila manualmente:

- [ ] Verificaste el espacio disponible en disco antes de desplegar.
- [ ] Revisas periódicamente el tamaño de `chuspapulse.db`.
- [ ] Tienes un proceso de backup periódico de `chuspapulse.db`.

```toml
[storage]
ruta_db = "chuspapulse.db"
```

> Ver: [docs/guia-migracion-esquema-bd.md](guia-migracion-esquema-bd.md)

---

## ✅ Verificación del arranque

- [ ] El binario se ejecuta correctamente (`--version` muestra la versión).
- [ ] Tras iniciar el agente, `/health` responde correctamente.
- [ ] Tras iniciar el agente, `/ready` responde correctamente.

```bash
./chuspapulse --version

# Con el agente en ejecución
curl http://localhost:8080/health
curl http://localhost:8080/ready
```

---

## ⚠️ Alertas

- [ ] Configuraste los umbrales de alerta (`cpu_max`, `ram_max` y `disco_max` en la sección `[alertas]`).
- [ ] Verificaste que las alertas se disparan correctamente con valores de prueba.
- [ ] Los umbrales de alerta son apropiados para tu entorno (no demasiado sensibles ni demasiado permisivos).

> Ver: [docs/alertas.md](alertas.md)

---

## 🔄 Arranque automático con systemd

- [ ] Instalaste ChuspaPulse como servicio systemd para reinicio automático ante fallos.
- [ ] El servicio está habilitado para arrancar con el sistema.
- [ ] Verificaste que el servicio arranca correctamente tras un reinicio.

```ini
# /etc/systemd/system/chuspapulse.service
[Unit]
Description=ChuspaPulse - Monitor de infraestructura
After=network.target

[Service]
Type=simple
User=chuspapulse
WorkingDirectory=/opt/chuspapulse
ExecStart=/opt/chuspapulse/chuspapulse --config /opt/chuspapulse/pulso.toml
Restart=on-failure
RestartSec=5

[Install]
WantedBy=multi-user.target
```

```bash
# Habilitar e iniciar el servicio
sudo systemctl daemon-reload
sudo systemctl enable chuspapulse
sudo systemctl start chuspapulse

# Verificar que está corriendo
sudo systemctl status chuspapulse
```

---

## 🌐 Red y firewall

- [ ] El puerto de ChuspaPulse está restringido por firewall a IPs confiables.
- [ ] El servidor no está expuesto directamente a internet sin protección adicional.
- [ ] Verificaste que el puerto configurado no está en uso por otro proceso.

```bash
# Verificar que el puerto está disponible
ss -tlnp | grep 8080
```

---

## 📋 Logs

- [ ] El nivel de log está configurado como `info` o superior (no `debug`) en producción.
- [ ] Los logs se están escribiendo correctamente.
- [ ] Tienes un proceso de rotación de logs configurado.

```toml
[general]
nivel_log = "info"
```

---

## Resumen rápido

| Área | Obligatorio |
|------|------------|
| Acceso restringido por red (localhost, firewall o proxy) | Sí, si es accesible en red |
| TLS en un proxy reverso | Sí, si es accesible fuera de localhost |
| Espacio en disco y backup de la base | Sí, siempre |
| `/health` y `/ready` tras el arranque | Sí, tras cada despliegue |
| Alertas | Recomendado |
| systemd | Recomendado para producción |
| Firewall | Sí, si es accesible en red |
| Logs en `info` | Sí, siempre |