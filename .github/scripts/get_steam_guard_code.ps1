param (
    [Parameter(Mandatory = $true)] [string]$Mailbox,
    # Optional Catchmail API key (raises the rate limit). Falls back to the CATCHMAIL_API_KEY env var.
    [string]$ApiKey = $env:CATCHMAIL_API_KEY
)

$ErrorActionPreference = "Stop"

# Configuration
$CatchmailBoxApi = "https://api.catchmail.io/api/v1/mailbox?address=${Mailbox}"
$CatchmailMsgApi = "https://api.catchmail.io/api/v1/message"

# Start looking for emails that arrived very recently (start time - 1 minute)
# We format as a string (yyyyMMddTHHmmss) to match Catchmail IDs for simple lexicographical comparison
$StartTimeStr = (Get-Date ([DateTime]::UtcNow).AddMinutes(-1) -Format "yyyyMMddTHHmmss")
$MaxWaitSeconds = 180
$TimeoutDate = (Get-Date).AddSeconds($MaxWaitSeconds)

# Anonymous Catchmail access allows ONE request (of any kind) every 20 seconds per IP.
# Every call, list, fetch or delete, goes through Invoke-Catchmail, which spaces them out.
$Headers = @{}
if ($ApiKey) {
    $Headers["X-API-Key"] = $ApiKey
    $MinRequestGapSeconds = 1
}
else {
    $MinRequestGapSeconds = 21
}
$script:NextRequestTime = Get-Date

function Invoke-Catchmail {
    param (
        [string]$Uri,
        [string]$Method = "Get",
        [switch]$NoRetry
    )

    while ($true) {
        $wait = ($script:NextRequestTime - (Get-Date)).TotalSeconds
        if ($wait -gt 0) {
            if ((Get-Date).AddSeconds($wait) -gt $TimeoutDate) {
                $remaining = ($TimeoutDate - (Get-Date)).TotalSeconds
                if ($remaining -gt 0) { Start-Sleep -Seconds ([Math]::Ceiling($remaining)) }
                throw "Out of time waiting for the Catchmail rate limit."
            }
            Start-Sleep -Seconds ([Math]::Ceiling($wait))
        }

        try {
            $result = Invoke-RestMethod -Uri $Uri -Method $Method -Headers $Headers
            $script:NextRequestTime = (Get-Date).AddSeconds($MinRequestGapSeconds)
            return $result
        }
        catch {
            $statusCode = $null
            if ($_.Exception.Response) { $statusCode = [int]$_.Exception.Response.StatusCode }

            if ($statusCode -ne 429 -or $NoRetry) {
                $script:NextRequestTime = (Get-Date).AddSeconds($MinRequestGapSeconds)
                throw
            }

            # Rate limited (the limit is per IP, so other users of a shared runner IP count too).
            # Wait as long as Retry-After says, then retry this same request rather than starting over.
            $delay = $MinRequestGapSeconds
            try {
                $retryAfter = $_.Exception.Response.Headers.GetValues("Retry-After") | Select-Object -First 1
                if ($retryAfter -match '^\d+$') { $delay = [int]$retryAfter + 1 }
            }
            catch { }

            Write-Warning "Rate limited by Catchmail (HTTP 429). Retrying in $delay seconds..."
            $script:NextRequestTime = (Get-Date).AddSeconds($delay)
        }
    }
}

Write-Host "Monitoring mailbox $Mailbox for Steam Guard code..." -ForegroundColor Cyan
Write-Host "Looking for emails with ID > $StartTimeStr" -ForegroundColor Gray

$checkedIds = @{}

while ((Get-Date) -lt $TimeoutDate) {
    try {
        $response = Invoke-Catchmail -Uri $CatchmailBoxApi

        $messages = if ($response.messages) { $response.messages } else { @() }

        # Filter for unchecked messages newer than StartTime, newest first, Steam-looking subjects first
        $targetMsgs = $messages | Where-Object {
            $id = $_.id
            if ([string]::IsNullOrWhiteSpace($id) -or $checkedIds.ContainsKey($id)) { return $false }

            # IDs look like timestamps (e.g. 20261213T195902-1426)
            if ($id -notmatch '^\d{8}T\d{6}') {
                Write-Host "Skipping non-conforming ID: $id" -ForegroundColor DarkGray
                return $false
            }

            return $id -gt $StartTimeStr
        } | Sort-Object -Property @{ Expression = { $_.subject -match 'Steam' }; Descending = $true }, @{ Expression = { $_.id }; Descending = $true }

        foreach ($msg in $targetMsgs) {
            $msgId = $msg.id
            $msgUrl = "${CatchmailMsgApi}/${msgId}?mailbox=${Mailbox}"

            Write-Host "Checking message $msgId (subject: '$($msg.subject)')..." -ForegroundColor DarkGray

            $msgDetails = Invoke-Catchmail -Uri $msgUrl
            $checkedIds[$msgId] = $true

            # extract body, handling potential API structure variations
            $textBody = if ($msgDetails.body_text) { $msgDetails.body_text }
            elseif ($msgDetails.body.text) { $msgDetails.body.text }
            else { $msgDetails | Out-String }

            # Regex for Steam Guard Code (5 chars, alphanumeric)
            if ($textBody -match 'Login Code\s+([A-Z0-9]{5})') {
                $SteamGuardCode = $Matches[1]
                Write-Host "Found Steam Guard code!" -ForegroundColor Green

                # Best effort: one attempt at deleting, after the rate-limit gap
                Write-Host "Deleting message $msgId..." -ForegroundColor Gray
                try {
                    Invoke-Catchmail -Uri $msgUrl -Method Delete -NoRetry | Out-Null
                }
                catch {
                    Write-Warning "Failed to delete message: $_"
                }

                # Output ONLY the code to standard output for capture
                Write-Output $SteamGuardCode
                exit 0
            }
        }
    }
    catch {
        Write-Warning "Error checking mailbox: $_"
    }
}

Write-Error "Timeout reached. Steam Guard code not found within $MaxWaitSeconds seconds."
exit 1
