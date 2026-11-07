// Global state
let updateInterval;
let currentData = {};
let fanAutoIntervalDirty = false;

// Initialize on page load
window.addEventListener('DOMContentLoaded', function() {
    loadData();
    updateInterval = setInterval(loadData, 2000);
});

// Load data from API
async function loadData() {
    try {
        const response = await fetch('/api/data');
        const data = await response.json();
        currentData = data;
        updateUI(data);
    } catch (error) {
        console.error('Error loading data:', error);
        document.getElementById('status').textContent = '❌ Connection Error';
        document.getElementById('status').className = 'status status-disconnected';
    }
}

// Update UI with data
function updateUI(data) {
    // Status
    const status = document.getElementById('status');
    if (data.mqttConnected) {
        status.textContent = '✅ Connected - MQTT Active';
        status.className = 'status status-connected';
    } else {
        status.textContent = '⚠️ Connected - MQTT Disconnected';
        status.className = 'status status-disconnected';
    }
    
    // Update temperature sensor grid dynamically
    updateTemperatureGrid(data);
    
    // Fan speed and RPM
    document.getElementById('fanSpeed').textContent = data.fanSpeed;
    document.getElementById('fan1RPM').textContent = data.fan1RPM || 0;
    document.getElementById('fan2RPM').textContent = data.fan2RPM || 0;
    
    // Manual mode
    const manualCheckbox = document.getElementById('manualMode');
    const modeLabel = document.getElementById('modeLabel');
    const manualControls = document.getElementById('manualControls');
    const fanSlider = document.getElementById('fanSlider');
    
    manualCheckbox.checked = data.manualMode;
    if (data.manualMode) {
        modeLabel.textContent = 'Mode: Manual';
        manualControls.style.display = 'block';
        fanSlider.value = data.manualFanSpeed;
    } else {
        modeLabel.textContent = 'Mode: Auto';
        manualControls.style.display = 'none';
    }
    
    // Fan control settings (only update if not currently being edited)
    if (document.activeElement.id !== 'activeSensorCount') {
        document.getElementById('activeSensorCount').value = data.activeSensorCount || 3;
    }
    if (document.activeElement.id !== 'fanMinTemp') {
        document.getElementById('fanMinTemp').value = data.fanMinTemp;
    }
    if (document.activeElement.id !== 'fanMaxTemp') {
        document.getElementById('fanMaxTemp').value = data.fanMaxTemp;
    }
    if (document.activeElement.id !== 'fanMinSpeed') {
        document.getElementById('fanMinSpeed').value = data.fanMinSpeed ?? 15;
    }
    if (!fanAutoIntervalDirty && document.activeElement.id !== 'fanAutoIntervalSeconds') {
        document.getElementById('fanAutoIntervalSeconds').value = data.fanAutoIntervalSeconds;
    }
    
    // MQTT enabled toggle
    const mqttEnabledCheckbox = document.getElementById('mqttEnabled');
    const mqttEnabledLabel = document.getElementById('mqttEnabledLabel');
    if (mqttEnabledCheckbox) {
        mqttEnabledCheckbox.checked = data.mqttEnabled;
        mqttEnabledLabel.textContent = data.mqttEnabled ? 'MQTT: Enabled' : 'MQTT: Disabled';
    }
    
    // MQTT settings (only update if not currently being edited)
    if (document.activeElement.id !== 'mqttBroker') {
        document.getElementById('mqttBroker').value = data.mqttBroker;
    }
    if (document.activeElement.id !== 'mqttPort') {
        document.getElementById('mqttPort').value = data.mqttPort;
    }
    if (document.activeElement.id !== 'mqttUser') {
        document.getElementById('mqttUser').value = data.mqttUser || '';
    }
    if (document.activeElement.id !== 'mqttTopicPrefix') {
        document.getElementById('mqttTopicPrefix').value = data.mqttTopicPrefix;
    }
    
    // MQTT status
    const mqttStatus = document.getElementById('mqttStatus');
    if (data.mqttConnected) {
        mqttStatus.textContent = 'Connected';
        mqttStatus.className = 'status-badge connected';
    } else {
        mqttStatus.textContent = 'Disconnected';
        mqttStatus.className = 'status-badge disconnected';
    }
    
    // System info
    document.getElementById('ipAddress').textContent = data.ipAddress;
    document.getElementById('uptime').textContent = data.uptime;
}

// Format temperature display
function formatTemp(temp) {
    if (temp === undefined || temp === null || temp < -900) {
        return 'N/A';
    }
    return temp.toFixed(1) + '°C';
}

// Update temperature sensor grid dynamically
function updateTemperatureGrid(data) {
    const tempGrid = document.getElementById('tempGrid');
    const sensorCount = data.activeSensorCount || 5;
    
    // Clear existing sensors
    tempGrid.innerHTML = '';
    
    // Create sensor cards for active sensors
    for (let i = 1; i <= sensorCount; i++) {
        const tempValue = data['temp' + i];
        const card = document.createElement('div');
        card.className = 'card temp-card';
        
        // Add warning class if temperature is high
        if (tempValue > data.fanMaxTemp) {
            card.classList.add('temp-warning');
        }
        
        card.innerHTML = `
            <h3>🌡️ Sensor ${i}</h3>
            <div class="temp-value">${formatTemp(tempValue)}</div>
        `;
        
        tempGrid.appendChild(card);
    }
}

// Toggle manual mode
async function toggleManualMode() {
    const manual = document.getElementById('manualMode').checked;
    
    try {
        const response = await fetch('/api/fan', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                manual: manual,
                speed: manual ? parseInt(document.getElementById('fanSlider').value) : 0
            })
        });
        
        if (response.ok) {
            loadData(); // Refresh data
        }
    } catch (error) {
        console.error('Error toggling manual mode:', error);
        alert('Failed to update manual mode');
    }
}

// Set manual fan speed
async function setManualFan(speed) {
    document.getElementById('fanSlider').value = speed;
    
    try {
        const response = await fetch('/api/fan', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                manual: true,
                speed: speed
            })
        });
        
        if (response.ok) {
            document.getElementById('manualMode').checked = true;
            loadData(); // Refresh data
        }
    } catch (error) {
        console.error('Error setting fan speed:', error);
        alert('Failed to set fan speed');
    }
}

// Update fan speed from slider
document.addEventListener('DOMContentLoaded', function() {
    const slider = document.getElementById('fanSlider');
    if (slider) {
        slider.addEventListener('change', function() {
            setManualFan(parseInt(this.value));
        });
    }
    document.getElementById('fanAutoIntervalSeconds').addEventListener('input', function() {
        fanAutoIntervalDirty = true;
    });
});

// Save fan configuration
async function saveFanConfig() {
    const activeSensorCount = parseInt(document.getElementById('activeSensorCount').value);
    const fanMinTemp = parseFloat(document.getElementById('fanMinTemp').value);
    const fanMaxTemp = parseFloat(document.getElementById('fanMaxTemp').value);
    const fanMinSpeed = parseInt(document.getElementById('fanMinSpeed').value);
    const intervalInput = document.getElementById('fanAutoIntervalSeconds').value;
    const fanAutoIntervalSeconds = Number(intervalInput);
    
    if (activeSensorCount < 1 || activeSensorCount > 5) {
        alert('Active sensor count must be between 1 and 5!');
        return;
    }
    
    if (fanMinTemp >= fanMaxTemp) {
        alert('Min temperature must be lower than max temperature!');
        return;
    }
    
    if (fanMinSpeed < 0 || fanMinSpeed > 100) {
        alert('Min fan speed must be between 0% and 100%!');
        return;
    }
    if (intervalInput === '' || !Number.isInteger(fanAutoIntervalSeconds) ||
        fanAutoIntervalSeconds < 2 || fanAutoIntervalSeconds > 3600) {
        alert('Auto speed change interval must be a whole number between 2 and 3600 seconds!');
        return;
    }
    
    try {
        const response = await fetch('/api/config', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                activeSensorCount: activeSensorCount,
                fanMinTemp: fanMinTemp,
                fanMaxTemp: fanMaxTemp,
                fanMinSpeed: fanMinSpeed,
                fanAutoIntervalSeconds: fanAutoIntervalSeconds
            })
        });
        
        const result = await response.json();
        if (result.success) {
            fanAutoIntervalDirty = false;
            alert('Fan settings saved successfully!');
            loadData();
        } else {
            alert('Failed to save fan settings: ' + (result.message || 'Unknown error'));
        }
    } catch (error) {
        console.error('Error saving fan config:', error);
        alert('Failed to save fan settings');
    }
}

// Toggle MQTT enable/disable
async function toggleMQTT() {
    const mqttEnabled = document.getElementById('mqttEnabled').checked;
    
    try {
        const response = await fetch('/api/config', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                mqttEnabled: mqttEnabled
            })
        });
        
        const result = await response.json();
        if (result.success) {
            const label = document.getElementById('mqttEnabledLabel');
            label.textContent = mqttEnabled ? 'MQTT: Enabled' : 'MQTT: Disabled';
            alert(mqttEnabled ? 'MQTT enabled!' : 'MQTT disabled!');
            loadData(); // Refresh data
        } else {
            alert('Failed to update MQTT status');
            // Revert checkbox
            document.getElementById('mqttEnabled').checked = !mqttEnabled;
        }
    } catch (error) {
        console.error('Error toggling MQTT:', error);
        alert('Failed to update MQTT status');
        // Revert checkbox
        document.getElementById('mqttEnabled').checked = !mqttEnabled;
    }
}

// Save MQTT configuration
async function saveMqttConfig() {
    const mqttBroker = document.getElementById('mqttBroker').value;
    const mqttPort = parseInt(document.getElementById('mqttPort').value);
    const mqttUser = document.getElementById('mqttUser').value;
    const mqttPassword = document.getElementById('mqttPassword').value;
    const mqttTopicPrefix = document.getElementById('mqttTopicPrefix').value;
    
    if (!mqttBroker || !mqttPort) {
        alert('MQTT Broker and Port are required!');
        return;
    }
    
    try {
        const response = await fetch('/api/config', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                mqttBroker: mqttBroker,
                mqttPort: mqttPort,
                mqttUser: mqttUser,
                mqttPassword: mqttPassword,
                mqttTopicPrefix: mqttTopicPrefix
            })
        });
        
        const result = await response.json();
        if (result.success) {
            alert('MQTT settings saved successfully! Device will reconnect...');
            setTimeout(loadData, 3000); // Wait for reconnection
        } else {
            alert('Failed to save MQTT settings');
        }
    } catch (error) {
        console.error('Error saving MQTT config:', error);
        alert('Failed to save MQTT settings');
    }
}

// Restart device
async function restartDevice() {
    if (!confirm('Are you sure you want to restart the device?')) {
        return;
    }
    
    try {
        await fetch('/api/restart', {
            method: 'POST'
        });
        
        alert('Device is restarting... Please wait 10 seconds before refreshing.');
        clearInterval(updateInterval);
        
        setTimeout(function() {
            location.reload();
        }, 10000);
    } catch (error) {
        console.error('Error restarting device:', error);
    }
}

// ==================== WiFi Management ====================

// Load WiFi networks on page load
window.addEventListener('DOMContentLoaded', function() {
    loadWifiNetworks();
});

async function loadWifiNetworks() {
    try {
        const response = await fetch('/api/wifi/list');
        const data = await response.json();
        
        // Update WiFi status
        const wifiMode = document.getElementById('wifiMode');
        const connectedWifi = document.getElementById('connectedWifi');
        
        if (data.isHotspotMode) {
            wifiMode.textContent = '🔴 Hotspot Mode (No WiFi connected)';
            wifiMode.style.color = '#f44336';
            connectedWifi.textContent = 'ESP32-Rack-Setup';
        } else {
            wifiMode.textContent = '🟢 Connected';
            wifiMode.style.color = '#4CAF50';
            connectedWifi.textContent = data.connectedSSID || 'Unknown';
        }
        
        // Display saved networks
        const networksList = document.getElementById('wifiNetworksList');
        networksList.innerHTML = '';
        
        if (data.count === 0) {
            networksList.innerHTML = '<p class="info-text">No WiFi networks saved yet.</p>';
            return;
        }
        
        data.networks.forEach((network, index) => {
            const networkDiv = document.createElement('div');
            networkDiv.className = 'wifi-network-item';
            networkDiv.innerHTML = `
                <div class="wifi-network-info">
                    <strong>${index + 1}. ${network.ssid}</strong>
                    <span class="wifi-has-pass">${network.hasPassword ? '🔒 Password set' : '🔓 No password'}</span>
                </div>
                <button class="btn btn-danger btn-small" onclick="deleteWifiNetwork('${network.ssid}')">Delete</button>
            `;
            networksList.appendChild(networkDiv);
        });
        
    } catch (error) {
        console.error('Error loading WiFi networks:', error);
    }
}

async function addWifiNetwork() {
    const ssid = document.getElementById('newWifiSsid').value.trim();
    const password = document.getElementById('newWifiPassword').value;
    
    if (!ssid) {
        alert('Please enter a network SSID!');
        return;
    }
    
    try {
        const response = await fetch('/api/wifi/add', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                ssid: ssid,
                password: password
            })
        });
        
        const result = await response.json();
        
        if (result.success) {
            alert(result.message + '\n\nRestart device to connect to the new network.');
            document.getElementById('newWifiSsid').value = '';
            document.getElementById('newWifiPassword').value = '';
            loadWifiNetworks(); // Reload list
        } else {
            alert('Failed: ' + result.message);
        }
    } catch (error) {
        console.error('Error adding WiFi network:', error);
        alert('Failed to add WiFi network');
    }
}

async function deleteWifiNetwork(ssid) {
    if (!confirm(`Delete WiFi network "${ssid}"?`)) {
        return;
    }
    
    try {
        const response = await fetch('/api/wifi/delete', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                ssid: ssid
            })
        });
        
        const result = await response.json();
        
        if (result.success) {
            alert('Network deleted successfully!');
            loadWifiNetworks(); // Reload list
        } else {
            alert('Failed: ' + result.message);
        }
    } catch (error) {
        console.error('Error deleting WiFi network:', error);
        alert('Failed to delete WiFi network');
    }
}

async function scanWifiNetworks() {
    const scanButton = event.target;
    const scanResults = document.getElementById('wifiScanResults');
    const scanResultsList = document.getElementById('scanResultsList');
    
    scanButton.disabled = true;
    scanButton.textContent = 'Scanning...';
    scanResultsList.innerHTML = '<p>Scanning for WiFi networks...</p>';
    scanResults.style.display = 'block';
    
    try {
        const response = await fetch('/api/wifi/scan');
        const data = await response.json();
        
        scanResultsList.innerHTML = '';
        
        if (data.networks.length === 0) {
            scanResultsList.innerHTML = '<p>No networks found.</p>';
        } else {
            data.networks.forEach(network => {
                const networkDiv = document.createElement('div');
                networkDiv.className = 'scan-result-item';
                networkDiv.innerHTML = `
                    <div class="scan-result-info">
                        <strong>${network.ssid}</strong>
                        <span class="signal-strength">Signal: ${network.rssi} dBm</span>
                        <span class="wifi-encryption">${network.encryption === 'open' ? '🔓 Open' : '🔒 Encrypted'}</span>
                    </div>
                    <button class="btn btn-primary btn-small" onclick="selectScannedNetwork('${network.ssid}')">Select</button>
                `;
                scanResultsList.appendChild(networkDiv);
            });
        }
    } catch (error) {
        console.error('Error scanning WiFi networks:', error);
        scanResultsList.innerHTML = '<p style="color: red;">Scan failed!</p>';
    } finally {
        scanButton.disabled = false;
        scanButton.textContent = 'Scan Networks';
    }
}

function selectScannedNetwork(ssid) {
    document.getElementById('newWifiSsid').value = ssid;
    document.getElementById('newWifiPassword').focus();
    
    // Scroll to add network section
    document.querySelector('.add-wifi-section').scrollIntoView({ behavior: 'smooth' });
}
