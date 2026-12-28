param (
    [Parameter(Mandatory = $true)] [string]$Mailbox,
    [string]$ApiKey = $env:MICROMAIL_API_KEY,
    [string]$BaseUrl = $(if ($env:MICROMAIL_URL) { $env:MICROMAIL_URL } else { "https://mail.lobby.zaphop.com" })
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($ApiKey)) {
    Write-Error "MicroMail API key is required. Pass -ApiKey or set the MICROMAIL_API_KEY environment variable."
    exit 1
}

# Start looking for emails that arrived very recently (start time - 1 minute, UTC ISO-8601)
$StartTimeUtc = ([DateTime]::UtcNow).AddMinutes(-1).ToString("o")
$MessagesApi = "$($BaseUrl.TrimEnd('/'))/api/messages?startDatetime=$([uri]::EscapeDataString($StartTimeUtc))"
$Headers = @{
    "x-api-key" = $ApiKey
}

$MaxWaitSeconds = 60
$PollInterval = 5
$TimeoutDate = (Get-Date).AddSeconds($MaxWaitSeconds)

Write-Host "Monitoring mailbox $Mailbox via MicroMail for Steam Guard code..." -ForegroundColor Cyan
Write-Host "Looking for emails received at or after $StartTimeUtc" -ForegroundColor Gray

while ((Get-Date) -lt $TimeoutDate) {
    try {
        $response = Invoke-RestMethod -Uri $MessagesApi -Method Get -Headers $Headers
        $messages = @($response)

        foreach ($msg in $messages) {
            if ($null -eq $msg) { continue }
            if ($msg.to -and ($msg.to -notcontains $Mailbox)) { continue }

            Write-Host "Checking message $($msg.id) ($($msg.subject))..." -ForegroundColor DarkGray

            $textBody = if ($msg.body) { $msg.body } else { "" }

            # Regex for Steam Guard Code (5 chars, alphanumeric)
            if ($textBody -match 'Login Code\s+([A-Z0-9]{5})') {
                $SteamGuardCode = $Matches[1]
                Write-Host "Found Steam Guard code!" -ForegroundColor Green

                # Output ONLY the code to standard output for capture
                Write-Output $SteamGuardCode
                exit 0
            }
        }
    }
    catch {
        Write-Warning "Transient error checking mailbox: $_"
    }

    Start-Sleep -Seconds $PollInterval
}

Write-Error "Timeout reached. Steam Guard code not found within $MaxWaitSeconds seconds."
exit 1
