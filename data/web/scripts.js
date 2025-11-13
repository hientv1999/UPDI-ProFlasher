function pageBusy(busy) {
    document.body.style.pointerEvents = busy ? 'none' : 'auto';
    document.body.style.opacity = busy ? '0.5' : '1';

    const usageSection = document.querySelector('.usage-section');
    const toggleDisplay = busy ? 'none' : 'block';

    // Internal usage elements
    ['usageBarInternal', 'usageTextInternal'].forEach(id => {
        const el = document.getElementById(id);
        if (el) el.style.display = toggleDisplay;
    });

    // External usage elements
    if (extPlug && (extStorageStatus == 0)) {
        ['usageBarExternal', 'usageTextExternal'].forEach(id => {
            const el = document.getElementById(id);
            if (el) el.style.display = toggleDisplay;
        });
    }

    if (busy) {
        const loadingCell = document.createElement('div');
        loadingCell.className = 'spinner';
        usageSection.appendChild(loadingCell);
    } else {
        document.querySelectorAll('.spinner, .initialLoading').forEach(el => el.remove());
    }
}

function uploadingBusy(busy){
    const uploadSection = document.querySelectorAll('#uploadSection');
    
    uploadSection.forEach(uploadSection => {
        uploadSection.style.display = busy ? 'none' : 'block'; // Toggle display based on busy state
    });
}

function updateTable(fileDataArray, selectedFile) {
    const fileListInternal = document.getElementById('fileListInternal'); // Get tbody element of the file table
    const fileListExternal = document.getElementById('fileListExternal');
    // Clear the current table content
    fileListInternal.innerHTML = "";
    fileListExternal.innerHTML = "";

    let selectedRowParent = null;

    // Loop through the provided file data array to populate the table
    fileDataArray.forEach(fileData => {
        addFileToTable(fileData);
        // Store the correct tbody for highlighting later
        if (fileData.fileName === selectedFile) {
            selectedRowParent = fileData.onExt ? fileListExternal : fileListInternal;
        }
    });

    // Highlight the selected row
    if (selectedRowParent) {
        // Trigger click on the correct tab link
        if (selectedRowParent.id === 'fileListExternal') {
            document.querySelector('nav a[onclick*="external-storage"]').click();
        } else {
            document.querySelector('nav a[onclick*="internal-storage"]').click();
        }
        const rows = selectedRowParent.querySelectorAll('tr');
        rows.forEach(row => {
            const nameCell = row.querySelector('td');
            if (nameCell && nameCell.textContent === selectedFile) {
                selectFile(row);
            }
        });
    } else {
        document.querySelector('nav a[onclick*="internal-storage"]').click();
    }
}

function removePendingRow(external_storage) {
    // Choose the target table based on external_storage flag
    const targetTable = external_storage 
        ? document.getElementById("fileListExternal") 
        : document.getElementById("fileListInternal");

    // Get all rows in the target table
    const rows = targetTable.querySelectorAll('tr');

    // Remove the last row if any rows exist
    if (rows.length > 0) {
        targetTable.removeChild(rows[rows.length - 1]);
    }
}

function addFileToTable(fileData) {
    const fileList = document.getElementById(fileData.onExt ? 'fileListExternal' : 'fileListInternal');
    const newRow = document.createElement('tr');

    const appendCell = (content, isLoading = false, editable = false, fwName = "") => {
        const cell = document.createElement('td');
        cell.innerHTML = isLoading ? '<div class="spinner"></div>' : content;
        if (!isLoading && editable) {
            cell.contentEditable = true;
            cell.classList.add('editable-cell');
            const MAX_CHIP_LEN = 16;

            // Prevent typing beyond the limit
            cell.addEventListener('beforeinput', (e) => {
                const selection = window.getSelection();
                const currentText = cell.textContent;
                const nextText =
                    currentText.slice(0, selection.anchorOffset) +
                    (e.data ?? '') +
                    currentText.slice(selection.focusOffset);

                // Prevent typing beyond max length
                if (nextText.length > MAX_CHIP_LEN && e.inputType.startsWith('insert')) {
                    e.preventDefault();
                }

                // Forbid Enter / new lines
                if (e.inputType === 'insertParagraph') {
                    e.preventDefault();
                }
            });

            cell.addEventListener('focus', () => cell.classList.add('editing'));

            cell.addEventListener('blur', () => {
                cell.classList.remove('editing')
                const newValue = cell.textContent.trim();
                if (newValue != content){
                    pageBusy(true);
                    const xhr = new XMLHttpRequest();
                    xhr.open('POST', '/action', true);
                    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
                    xhr.onload = function() {
                        if (xhr.status === 200) {
                            
                        } else if (xhr.status === 400) {
                            cell.innerHTML = content; // Revert to old value
                            try {
                                showAlert('Failed to change chip name', response.error);  // Log the error message
                            } catch (e) {
                                // Do nothing on error
                            }
                        } else {
                            cell.innerHTML = content; // Revert to old value
                            showAlert('Failed to change chip name', 'Unknown Error');
                        }
                        pageBusy(false); // Reset the page state
                    };

                    xhr.onerror = function() {
                        cell.innerHTML = content; // Revert to old value
                        showAlert('Failed to change chip name', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
                        pageBusy(false); // Reset the page state
                    };

                    // Send the selected file name in the request body as JSON
                    xhr.send(JSON.stringify({ 
                        type: ActionType.RENAME_CHIPNAME,
                        sel: fwName,  // Use the selected file name from the row
                        chip: newValue
                    }));
                }
            });
        } else {
            cell.onclick = () => sendSelectFile(newRow);
        }
        newRow.appendChild(cell);
    };

    appendCell(fileData.fileName);
    appendCell(fileData.chipName ?? '', fileData.chipName === null, true, fileData.fileName);
    const maybeAppendSizeCell = (size) => {
        if (size === null) {
            appendCell('', true);
        } else {
            if (size === 0){
                appendCell('');
            } else {
                appendCell(`${formatBytes(size)} Bytes`);
            }
        }
    };

    maybeAppendSizeCell(fileData.hexSize);   
    maybeAppendSizeCell(fileData.eepSize);   
    maybeAppendSizeCell(fileData.usrSize);   
    maybeAppendSizeCell(fileData.fuseSize);  
    maybeAppendSizeCell(fileData.lockSize);  

    

    const deleteCell = document.createElement('td');
    deleteCell.className = "delete-icon";
    deleteCell.innerHTML = "🗑️";
    deleteCell.onclick = event => deleteFile(event, fileData.fileName, fileData.onExt);
    newRow.appendChild(deleteCell);

    fileList.appendChild(newRow);
}

function openTab(tabName, element) {
    // Deactivate all tabs
    const tabs = document.querySelectorAll('nav a');
    tabs.forEach(tab => tab.classList.remove('active'));

    // Always activate the clicked tab
    element.classList.add('active');

    // Hide all tab content
    const tabContents = document.querySelectorAll('.tab-content');
    tabContents.forEach(content => content.classList.remove('active-content'));

    // Special case: External Storage tab with external storage error
    if (tabName === 'external-storage' && (!extPlug || (extStorageStatus !== 0))) {  
        if (!extPlug){
            showAlert('Failed to fetch data from external storage', "No external storage detected"); 
        } else {
            if (extStorageStatus !== 1){
                showAlert('Failed to fetch data from external storage', ext_storage_msg[extStorageStatus-1]);      
            } else {
                showOption(ext_storage_msg[extStorageStatus-1], 'Format Card to FAT32?', formatExternalStorage); 
            }
        }
        return; // Do not activate tab content
    }

    // Normal case: show the tab content
    document.getElementById(tabName).classList.add('active-content');
}

function selectFile(row){
    const rowsInternal = document.querySelectorAll('#fileListInternal tr');
    rowsInternal.forEach(r => r.classList.remove('selected'));
    const rowsExternal = document.querySelectorAll('#fileListExternal tr');
    rowsExternal.forEach(r => r.classList.remove('selected'));
    row.classList.add('selected');
}

function updateClkSliderOnProtocolChange() {
    let new_min, new_max;
    switch (currentParamValues['ProgProtocol']){
        case 0:
            new_min = 1;                
            new_max = 9;
        break;

        case 1:
            new_min = 1;
            new_max = 33;
        break;

        case 2:
            new_min = 2;
            new_max = 80;
        break;
    }
    if (currentParamValues['ProgClk'] < new_min) {
        currentParamValues['ProgClk'] = new_min; // Reset to minimum if out of range
    } else if (currentParamValues['ProgClk'] > new_max) {
        currentParamValues['ProgClk'] = new_max; // Reset to maximum if out of range
    }   
    document.getElementById('ProgClkValue').textContent = currentParamValues['ProgClk'] + '00KHz';
    document.getElementById('ProgClk').min = new_min;
    document.getElementById('ProgClk').max = new_max;
}

function fetchInitialData() {
    pageBusy(true);
    uploadingBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/action', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = () => {
        document.body.style.visibility = 'visible';
        if (xhr.status === 200) {
            const response = JSON.parse(xhr.responseText);
            const paramMap = {
                engr: { type: 'checkbox' }, ProgMode: {type: 'select'},
                ProgProtocol: {type: 'select'},  ProgClk: { suffix: '00KHz'},
                ProgVolt: {type: 'select'}, CusVolt: { suffix: 'V'}, 
                LEDBrgt: { suffix: '%' }, ScnBrgt: { suffix: '%' },
                SlpTmr: { suffix: 'm' }, AutoProg: { suffix: 'ms' },
                Vol: { suffix: '%' }
            };
            for (const [key, options] of Object.entries(paramMap)) {
                const el = document.getElementById(key);
                if (!el) continue;
                if (options.type === 'checkbox') el.checked = response[key];
                else {
                    currentParamValues[key] = response[key];
                    el.value = currentParamValues[key];
                    if (options.type !== 'select'){
                        const valueEl = document.getElementById(key + 'Value');
                        if (valueEl) valueEl.textContent = currentParamValues[key] + (options.suffix || '');
                    }
                }
            }
            // special check for Operating Protocol
            updateClkSliderOnProtocolChange();
            currentDeviceName = response.name;
            setDeviceName(response.name);
            updateUsageBar('Internal', response.usedInt, response.totalInt);
            extPlug = response.extPlug;
            extStorageStatus = response.extStatus;
            if (extPlug && (extStorageStatus == 0)){
                updateUsageBar('External', response.usedExt, response.totalExt);
            }
            updateTable(response.firmwareArray, response.selectedFirmware);
            updateFirmwareVersion("Current Firmware Version: " + response.fwVersion);
        } else if (xhr.status === 400) {
            try {
                const response = JSON.parse(xhr.responseText);
                showAlert('Failed to fetch initial data', response.error);
            } catch {}
        } else showAlert('Failed to fetch initial data', 'Unknown Error');
        pageBusy(false);
        uploadingBusy(false);
    };
    xhr.onerror = () => {
        showAlert('Failed to fetch initial data', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        pageBusy(false);
        uploadingBusy(false);
    };
    xhr.send(JSON.stringify({
        type: ActionType.FETCH_DATA
    }));
}

function sendSelectFile(row) {
    pageBusy(true);
    // Get the selected file name from the row
    const selectedFileName = row.querySelector('td').innerText; // Assuming the file name is in the first <td> of the row

    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/action', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {
            // Update the selected file
            selectFile(row);
        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to select the file', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
        } else {
            showAlert('Failed to select the file', 'Unknown Error');
        }
        pageBusy(false); // Reset the page state
    };

    xhr.onerror = function() {
        showAlert('Failed to select the file', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        type: ActionType.SELECT_FW,
        sel: selectedFileName  // Use the selected file name from the row
    }));
}

function deleteFile(event, fileName, external_storage) {
    event.stopPropagation();
    
    const row = event.target.closest('tr');
    if (row) {
        const fileListInternal = document.getElementById('fileListInternal');
        const fileListExternal = document.getElementById('fileListExternal');
        const targetTable = external_storage ? fileListExternal : fileListInternal;
        const otherTable = external_storage ? fileListInternal : fileListExternal;

        const rows = targetTable.querySelectorAll('tr');
        const rowIndex = Array.from(rows).indexOf(row);
        const selectedRow = targetTable.querySelector('.selected');
        const isSelectedRow = selectedRow === row;
        let selectedFileName = "";

        row.remove();

        // Auto-select nearest file
        const remainingRows = targetTable.querySelectorAll('tr');
        if (isSelectedRow) {
            if (remainingRows.length > 0) {
                const nearestRow = rowIndex > 0 ? remainingRows[rowIndex - 1] : remainingRows[0];
                selectFile(nearestRow, external_storage);
                selectedFileName = nearestRow.querySelector('td').innerText;
            } else {
                const otherRows = otherTable.querySelectorAll('tr');
                if (otherRows.length > 0) {
                    const fallbackRow = otherRows[0];
                    const fallbackExternal = otherTable === fileListExternal;
                    selectFile(fallbackRow, fallbackExternal);
                    selectedFileName = fallbackRow.querySelector('td').innerText;
                } else {
                    // No rows left in either table
                    selectedFileName = "";
                }
            }
        } else if (selectedRow) {
            selectedFileName = selectedRow.querySelector('td').innerText;
        }

        pageBusy(true);

        const xhr = new XMLHttpRequest();
        xhr.open('POST', '/action', true);
        xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');

        xhr.onload = function () {
            if (xhr.status === 200) {
                const response = JSON.parse(xhr.responseText);
                updateUsageBar('Internal', response.usedInt, response.totalInt);
                if (external_storage) {
                    updateUsageBar('External', response.usedExt, response.totalExt);
                }
            } else if (xhr.status === 400) {
                try {
                    const response = JSON.parse(xhr.responseText);
                    showAlert('Failed to delete the file', response.error);
                } catch (e) {
                    // Do nothing
                }
            } else {
                showAlert('Failed to delete the file', 'Unknown Error');
            }
            pageBusy(false);
        };

        xhr.onerror = function () {
            showAlert('Failed to delete the file', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
            pageBusy(false);
        };

        xhr.send(JSON.stringify({
            type: ActionType.DELETE_FW,
            del: fileName,
            sel: selectedFileName,
            onExt: external_storage
        }));
    }
}

function formatBytes(num) {
    return num.toString().replace(/\B(?=(\d{3})+(?!\d))/g, ",");
}

function updateUsageBar(type, usedBytes, totalBytes) {
    if (type === 'Internal') {
        usedInt = usedBytes;
        totalInt = totalBytes;
    } else if (type === 'External') {
        usedExt = usedBytes;
        totalExt = totalBytes;
    } else {
        console.warn('Unknown usage bar type:', type);
        return;
    }
    const percentageUsed = (usedBytes / totalBytes) * 100;
    const usageFill = document.getElementById(`usageFill${type}`);
    const usageText = document.getElementById(`usageText${type}`);

    if (usageFill) {
        usageFill.style.width = percentageUsed + '%';
        usageFill.style.backgroundColor = interpolateColor(percentageUsed);
    }
    if (usageText) {
        usageText.innerHTML = `${percentageUsed.toFixed(2)}% used (${formatBytes(usedBytes)}/${formatBytes(totalBytes)} Bytes)`;
    }
}

function interpolateColor(percentage) {
    // Define the colors for the start (green) and end (red)
    const startColor = { r: 76, g: 175, b: 80 }; // Green
    const midColor = { r: 255, g: 230, b: 0 }; // Yellow for around 90%
    const endColor = { r: 255, g: 82, b: 82 }; // Red

    let color;

    // Calculate the ratio based on the defined thresholds
    if (percentage < 80) {
        // Keep green
        color = startColor;
    } else if (percentage <= 90) {
        // Transition from green to yellow to red
        const ratio = (percentage - 80) / 10; // Ratio from 0 to 1 over the last 10%
        const r = Math.round(startColor.r + (midColor.r - startColor.r) * (ratio ));
        const g = Math.round(startColor.g + (midColor.g - startColor.g) * (ratio ));
        const b = Math.round(startColor.b + (midColor.b - startColor.b) * (ratio ));
        color = { r, g, b };
    } else {
        // Transition from green to yellow to red
        const ratio = (percentage - 90) / 10; // Ratio from 0 to 1 over the last 10%
        const r = Math.round(midColor.r + (endColor.r - midColor.r) * (ratio ));
        const g = Math.round(midColor.g + (endColor.g - midColor.g) * (ratio ));
        const b = Math.round(midColor.b + (endColor.b - midColor.b) * (ratio ));
        color = { r, g, b };
    }

    return `rgb(${color.r}, ${color.g}, ${color.b})`;
}

function checkFileRequirement(file, external_storage) {
    const fileName = file.name;
    const baseName = fileName.slice(0, -4);
    
    // Check file extension and name length
    if (fileName.startsWith("dump")) {
        showAlert('Failed to upload file', 'File name starting with "dump" is reversed');
        return false;
    }
    if (baseName.length > 16) {
        showAlert('Failed to upload file', 'Maximum file name is 16 characters');
        return false;
    }

    // Check storage availability
    const buffer = 10000; // reserved space
    if (external_storage) {
        if (!extPlug){
            showAlert('Failed to upload file', "No external storage detected");
            return false;
        }
        if (extStorageStatus != 0){
            showAlert('Failed to upload file', ext_storage_msg[extStorageStatus-1]);
            return false;
        }
        if (file.size > totalExt - usedExt - buffer) {
            showAlert('Failed to upload file', 'File size exceeds the external storage remaining storage capacity');
            return false;
        }
    } else {
        if (file.size > totalInt - usedInt - buffer) {
            showAlert('Failed to upload file', 'File size exceeds the device remaining storage capacity');
            return false;
        }
    }

    // Check total number of files
    const internalRows = document.getElementById("fileListInternal").rows;
    const externalRows = document.getElementById("fileListExternal").rows;
    if (internalRows.length + externalRows.length >= 100) {
        showAlert('Failed to upload file', 'The device can only store 100 firmwares max');
        return false;
    }

    // Check duplicates in both internal and external file lists
    const checkDuplicate = (rows, storageName) => {
        for (let row of rows) {
            const firstCell = row.cells[0];
            if (firstCell && firstCell.innerText === baseName) {
                showAlert('Failed to upload file', `File already exists in ${storageName} storage. Please choose a different file`);
                return true;
            }
        }
        return false;
    };

    if (checkDuplicate(internalRows, 'Internal') || checkDuplicate(externalRows, 'external storage')) {
        return false;
    }

    return true;
}

function handleFileInput(event, external_storage) {
    const files = event.target.files; // Get the files from the input

    // Check if more than one file is selected
    if (files.length > 1) {
        showAlert('Failed to upload file', 'Only one file upload is allowed at a time. Please select a single file.');
        return; // Exit the function if more than one file is selected
    }

    // Call the function to process the single file
    processFile(files[0], external_storage); // Process the first (and only) file
}

function processFile(file, external_storage) {
    // Check if the file meets the requirements
    if (!checkFileRequirement(file, external_storage)) {
        return; // Exit if the file doesn't meet the requirements
    }
    // Create a FormData object and add the file
    const formData = new FormData();
    formData.append('file', file);

    // Add the file details to the table
    addFileToTable({
        fileName: file.name,
        chipName: null,
        hexSize: null, 
        eepSize: null, 
        usrSize: null, 
        fuseSize: null,
        lockSize: null,
        onExt: external_storage
    });
    // Proceed to upload the file
    uploadFile(formData, external_storage);
}

function uploadFile(formData, external_storage) {
    // Create a new XMLHttpRequest
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/uploadFile', true);
    xhr.setRequestHeader("X-Storage-Type", external_storage ? "ext" : "int");
    xhr.onload = function() {
        if (xhr.status === 200) {
            // Parse the JSON response from the server
            const response = JSON.parse(xhr.responseText);
            removePendingRow(external_storage);
            if (response.error === undefined){
                addFileToTable({
                    fileName: response.fileName ?? null,
                    chipName: response.chipName ?? null,
                    hexSize: response.hexSize ?? null,
                    eepSize: response.eepSize ?? null,
                    usrSize: response.usrSize ?? null,
                    fuseSize: response.fuseSize ?? null,
                    lockSize: response.lockSize ?? null,
                    onExt: external_storage
                });
                // Update the storage usage bar based on the response
                updateUsageBar('Internal', response.usedInt, response.totalInt);
                if (extPlug && (extStorageStatus == 0)){
                    updateUsageBar('External', response.usedExt, response.totalExt);
                }
            } else {
                showAlert('Failed to upload file', response.error);  // Log the error message               
            }
        } else {
            // Handle the server response for file already existing or any other error
            const response = JSON.parse(xhr.responseText);
            try {
                showAlert('Failed to upload file', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            xhr.abort(); // Abort the upload if the upload is rejected
            removePendingRow(external_storage);
        }
        // Reset the page state when the upload is finished
        pageBusy(false);
        uploadingBusy(false);
    };

    
    xhr.onerror = function() {
        showAlert('Failed to upload file', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        pageBusy(false); // Reset the page state in case of an error
        uploadingBusy(false);
    };

    // Set the page to busy state while the upload is in progress
    pageBusy(true);
    uploadingBusy(true);

    // Send the FormData object containing the file
    xhr.send(formData);
}

function dragFileHandle(event, external_storage) {
    event.preventDefault(); // Prevent default behavior of the drop event

    const files = event.dataTransfer.files; // Get the files from the drop event

    // Check if more than one file is selected
    if (files.length > 1) {
        showAlert('Failed to upload file', 'Only one file upload is allowed at a time. Please select a single file.');
        return; // Exit the function if more than one file is selected
    }

    // Call the function to process the single file
    processFile(files[0], external_storage); // Process the first (and only) file
}

function updateFirmwareVersion(version) {
    const firmwareVersionElement = document.getElementById('firmwareVersion');
    if (firmwareVersionElement) {
        firmwareVersionElement.textContent = version; // Update the displayed firmware version
    }
}

// Handle file selection from the file input
function handleFirmwareInput(event) {
    event.preventDefault(); // Prevent default behavior of the drop event
    const files = event.dataTransfer.files; // Get the files from the drop event

    if (files.length > 2) {
        showAlert('Failed to update firmware', 'Maximum 2 files are allowed at a time. Please retry.');
        return;
    }

    // Convert FileListInternal to an array
    const fileQueue = Array.from(files);
    const uploadResults = {}; // To store success/failure for each file

    // Start uploading the first file
    uploadNextFile(fileQueue, uploadResults);
}

// Upload firmware via drag-and-drop or file input
function updateDeviceFirmware(event) {
    event.preventDefault(); // Prevent default behavior of the drop event
    const files = event.dataTransfer.files; // Get the files from the drop event

    if (files.length > 2) {
        showAlert('Failed to update firmware', 'Maximum 2 files are allowed at a time. Please retry.');
        return;
    }

    // Convert FileListInternal to an array
    const fileQueue = Array.from(files);
    const uploadResults = {}; // To store success/failure for each file

    // Start uploading the first file
    uploadNextFile(fileQueue, uploadResults);
}

// Function to upload files sequentially
function uploadNextFile(queue, uploadResults) {
    if (queue.length === 0) {
        // When all files are processed, show the final result
        showFinalUploadStatus(uploadResults);
        return;
    }

    const file = queue.shift(); // Get the next file from the queue
    if (!file.name.endsWith('.bin')) {
        uploadResults[file.name] = "Invalid file format";
        uploadNextFile(queue, uploadResults); // Continue to next file
        return;
    }

    pageBusy(true);
    uploadingBusy(true);

    const formData = new FormData();
    formData.append('file', file);

    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/updateDeviceFirmware', true);

    xhr.onload = function () {
        pageBusy(false);
        uploadingBusy(false);

        try {
            // Ensure the server response is valid JSON
            const response = xhr.responseText ? JSON.parse(xhr.responseText) : {};

            if (xhr.status === 200 && response.error == undefined) {
                uploadResults[file.name] = "Success";
            } else {
                uploadResults[file.name] = response.error || "Unknown error";
            }
        } catch (e) {
            uploadResults[file.name] = "Invalid server response"; // This is triggered if JSON parsing fails
        }

        uploadNextFile(queue, uploadResults); // Continue to the next file
    };

    xhr.onerror = function () {
        uploadResults[file.name] = "No WiFi connection";
        pageBusy(false);
        uploadingBusy(false);
        uploadNextFile(queue, uploadResults); // Continue to next file
    };

    xhr.send(formData);
}

function resetDevice(){
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/action', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {
           showAlert("Device is reset", "You can close this page");
        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to reset device', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            pageBusy(false); // Reset the page state
        } else {
            showAlert('Failed to reset device', 'Unknown Error');
            pageBusy(false); // Reset the page state
        }
    };

    xhr.onerror = function() {
        showAlert('Failed to reset device', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        type: ActionType.RESET
    }));
}

// Function to show final status message after both uploads
function showFinalUploadStatus(results) {
    let successList = [];
    let failureList = [];

    for (const [fileName, status] of Object.entries(results)) {
        if (status === "Success") {
            successList.push(fileName);
        } else {
            failureList.push(`${fileName}: ${status}`);
        }
    }

    let message = "";
    if (successList.length > 0) {
        message += `Successfully updated: ${successList.join(", ")}`;
    }
    if (failureList.length > 0) {
        message += `Failed to update: ${failureList.join(", ")}`;
        showAlert("Firmware update failed", message );
    } else {
        showOption(message, "Restart the device now to install the new firmware?", resetDevice);
    }
    
}

function updateSwitch(element) {
    const value = element.checked;
    const elementId = element.id;
    const originalState = !value; // revert on failure
    const switchNames = {
        engr: 'Engineer Mode',
    };
    const thisSwitchName = switchNames[elementId] || 'Unknown Switch';
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/updateParam', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function () {
        if (xhr.status !== 200) {
            let errorMsg = 'Unknown Error';
            try {
                const response = JSON.parse(xhr.responseText);
                if (response.error) errorMsg = response.error;
            } catch (e) {}

            showAlert(`Failed to toggle ${thisSwitchName}`, errorMsg);
            element.checked = originalState; // revert
        }
        pageBusy(false);
    };
    xhr.onerror = function () {
        showAlert(`Failed to toggle ${thisSwitchName}`, 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        element.checked = originalState; // revert
        pageBusy(false);
    };
    xhr.send(JSON.stringify({
        [elementId]: value
    }));
}

function updateSelect(element){
    const value = element.value;
    const elementId = element.id;
    const originalState = currentParamValues[elementId]; // revert on failure
    const selectName = {
        ProgMode: 'Mode',
        ProgProtocol: 'Operating Protocol',
        ProgVolt: 'Output Voltage',
    };
    const thisSelectName = selectName[elementId] || 'Unknown Select';
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/updateParam', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function () {
        if (xhr.status !== 200) {
            let errorMsg = 'Unknown Error';
            try {
                const response = JSON.parse(xhr.responseText);
                if (response.error) errorMsg = response.error;
            } catch (e) {}

            showAlert(`Failed to select ${thisSelectName}`, errorMsg);
            element.value = originalState; // revert
        }
        pageBusy(false);
    };
    xhr.onerror = function () {
        showAlert(`Failed to select ${thisSelectName}`, 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        element.value = originalState; // revert
        pageBusy(false);
    };
    xhr.send(JSON.stringify({ 
        [elementId]: parseInt(value, 10) 
    }))
}

function updateSlider(element, min, max, unit) {
    const value = parseFloat(element.value);
    const elementId = element.id;
    const originalValue = currentParamValues[elementId] ?? 0;
    const sliderNames = {
        CusVolt: 'Custom Voltage',
        ProgClk: 'Operating Clock',
        LEDBrgt: 'LED Brightness',
        ScnBrgt: 'Screen Brightness',
        SlpTmr: 'Sleep Tiner',
        AutoProg: 'Auto Program Trigger Delay',
        Vol: "Audio Volume",
        // add more mappings if needed
    };
    const thisSliderName = sliderNames[elementId] || 'Unknown Slider';
    // Validation: Example for 0-100 range sliders (adjust as needed)
    if (isNaN(value) || value < min || value > max) {
        showAlert('Invalid value', `${elementId} value must be between ${min}${unit} and ${max}${unit}.`);
        element.value = originalValue;
        updateSliderLabel(elementId, originalValue, unit);
        return;
    }
    // special check for Operating Protocol
    if (thisSliderName == 'Operating Protocol'){
        updateClkSliderOnProtocolChange();
    }
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/updateParam', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function () {
        if (xhr.status === 200) {
            currentParamValues[elementId] = value;
        } else {
            let errorMsg = 'Unknown Error';
            try {
                const response = JSON.parse(xhr.responseText);
                if (response.error) errorMsg = response.error;
            } catch (e) {}

            showAlert(`Failed to change ${thisSliderName}`, errorMsg);
            element.value = originalValue;  // revert on failure
        }
        updateSliderLabel(elementId, currentParamValues[elementId], unit);
        pageBusy(false);
    };
    xhr.onerror = function () {
        showAlert(`Failed to change ${thisSliderName}`, 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        element.value = originalValue;  // revert on failure
        updateSliderLabel(elementId, currentParamValues[elementId], unit);
        pageBusy(false);
    };
    xhr.send(JSON.stringify({
        [elementId]: value
    }));
}

function updateSliderLabel(elementId, value, unit) {
    document.getElementById(elementId + 'Value').innerHTML = value + unit;
}

function updateDeviceName(deviceName) {
    if (deviceName.length > 32){
        showAlert('Failed to set device name', 'Maximum device name is 32 characters');
    } else {
        const xhr = new XMLHttpRequest();
        xhr.open("POST", "/updateParam", true);  // Adjust URL as needed for server endpoint
        xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');  // Set content type to JSON
        xhr.onload = function() {
            if (xhr.status === 200) {
                currentDeviceName = deviceName;
            } else if (xhr.status === 400) {
                try {
                    showAlert('Failed to set device name', response.error);  // Log the error message
                } catch (e) {
                    // Do nothing on error
                }
            } else {
                showAlert('Failed to set device name', 'Unknown Error');
            }
            setDeviceName(currentDeviceName);
            pageBusy(false); // Reset the page state
        };

        xhr.onerror = function() {
            showAlert('Failed to set device name', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
            setDeviceName(currentDeviceName);
            pageBusy(false); // Reset the page state
        };

        // Send the request with the JSON payload
        xhr.send(JSON.stringify({
            name: deviceName  // Send the device name in JSON format
        }));
    }
}

function setDeviceName(name) {
    document.getElementById("deviceName").value = name;
    document.title = name; 
    document.getElementById("page-title").innerText = name;
}

function formatExternalStorage() {
    if (!extPlug || (extStorageStatus != 1)){
        showAlert('Failed to format external storage', 'Invalid request');       
    }
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/action', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {
           showAlert("Format successfully", "Please reload the page");
        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to format external storage', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            pageBusy(false); // Reset the page state
        } else {
            showAlert('Failed to format external storage', 'Unknown Error');
            pageBusy(false); // Reset the page state
        }
    };

    xhr.onerror = function() {
        showAlert('Failed to format external storage', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        type: ActionType.FORMAT_CARD
    }));
}

function showAlert(title, body) {
    const alertElement = document.getElementById('customAlert');
    const titleElement = alertElement.querySelector('h3');  // Target the title element
    const bodyElement = alertElement.querySelector('p');    // Target the body element
    
    // Set the title and body dynamically
    titleElement.innerHTML = title;
    bodyElement.innerHTML = body;
    
    // Display the alert box
    alertElement.style.display = 'flex';
    document.body.classList.add('alert-active');
}

function closeAlert() {
    // Hide the alert box when the button is clicked
    document.getElementById('customAlert').style.display = 'none';
    document.body.classList.remove('alert-active');
}

function showOption(title, body, action) {
    const modal = document.getElementById("customOption");
    document.getElementById("optionTitle").textContent = title;
    document.getElementById("optionBody").textContent = body;

    const yesBtn = document.getElementById("yesBtn");
    const noBtn = document.getElementById("noBtn");

    // Clean previous listeners to avoid duplicates
    yesBtn.replaceWith(yesBtn.cloneNode(true));
    noBtn.replaceWith(noBtn.cloneNode(true));

    // Re-fetch buttons after clone
    const newYesBtn = document.getElementById("yesBtn");
    const newNoBtn = document.getElementById("noBtn");

    newYesBtn.onclick = () => {
        modal.style.display = "none";
        if (typeof action === "function") {
            action();
        }
    };

    newNoBtn.onclick = () => {
        modal.style.display = "none";
    };

    modal.style.display = "flex";
}

const ActionType = {
    RESET: 0,
    FETCH_DATA: 1,
    SELECT_FW: 2,
    RENAME_CHIPNAME: 3,
    DELETE_FW: 4,
    FORMAT_CARD: 5
};

let usedInt = 0;
let totalInt = 0;
let extPlug = false;
let extStorageStatus = 1;
let usedExt = 0;
let totalExt = 0;
let currentParamValues = {
    ProgMode: 0,
    ProgProtocol: 0,
    ProgClk: 1,
    ProgVolt: 0,
    CusVolt: 1.2,
    AutoProg: 0,
    LEDBrgt: 0,
    ScnBrgt: 0,
    VolValue: 0,
    SlpTmr: 0,
    Vol: 0,
  // add other sliders here with their current values if needed
};
let currentDeviceName = "Folax"; 

let ext_storage_msg = [
    "Invalid external storage format",
    "Invalid external storage type",
    "Unknown external storage error"
];

// Call the function to fetch initial data when the page loads
window.addEventListener('load', fetchInitialData);

document.addEventListener('click', (e) => {
    // close all tooltips first
    document.querySelectorAll('.info-icon.active').forEach(el => el.classList.remove('active'));

    if (e.target.classList.contains('info-icon')) {
      e.target.classList.add('active'); // activate this one
      e.stopPropagation();
    }
});

// clicking anywhere else will close
document.addEventListener('click', () => {
    document.querySelectorAll('.info-icon.active').forEach(el => el.classList.remove('active'));
});
