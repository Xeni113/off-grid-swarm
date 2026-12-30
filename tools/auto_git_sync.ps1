param(
    [string]$CommitMessage = ""
)

$ErrorActionPreference = "SilentlyContinue"
$repo = "C:\Users\Asus\.gemini\antigravity\scratch\off-grid-swarm"
Set-Location $repo

# Enforce .gitignore so heavy environments/builds never upload
$ignoreRules = @(
    ".pio/",
    ".venv/",
    ".venv-1/",
    ".freebuff/",
    ".continue/",
    "__pycache__/",
    "*.pyc",
    "*.bak",
    "*.log",
    "*.obj",
    "*.zip",
    "_backup_*/"
)
$gitignorePath = Join-Path $repo ".gitignore"
$existingIgnore = if (Test-Path $gitignorePath) { Get-Content $gitignorePath } else { @() }
$mergedIgnore = ($existingIgnore + $ignoreRules) | Where-Object { $_.Trim() -ne "" } | Select-Object -Unique
[System.IO.File]::WriteAllLines($gitignorePath, $mergedIgnore, [System.Text.UTF8Encoding]::new($false))

# Untrack any accidentally cached heavy folders (keeps local files intact)
git rm -r --cached .pio .venv .venv-1 .freebuff .continue firmware/.pio 2>$null | Out-Null

# Ensure GitHub remote is configured
if (-not (git remote get-url origin 2>$null)) {
    git remote add origin "https://github.com/Xeni113/off-grid-swarm.git"
}

$branch = (git rev-parse --abbrev-ref HEAD 2>$null).Trim()
if (-not $branch -or $branch -eq "HEAD") { $branch = "master" }

# Stage all clean changes and commit if anything changed
git add -A
$changes = git status --porcelain
if ($changes) {
    if ([string]::IsNullOrWhiteSpace($CommitMessage)) {
        $stamp = Get-Date -Format "yyyy-MM-dd HH:mm"
        $CommitMessage = "chore: auto-sync V3.0 workspace updates ($stamp)"
    }
    Write-Host ">>> Committing changes to [$branch]..." -ForegroundColor Cyan
    git commit -m $CommitMessage
} else {
    Write-Host ">>> Working tree clean; checking for unpushed commits..." -ForegroundColor DarkYellow
}

Write-Host ">>> Pushing to https://github.com/Xeni113/off-grid-swarm ($branch)..." -ForegroundColor Cyan
git push -u origin $branch

if ($LASTEXITCODE -eq 0) {
    Write-Host "[SUCCESS] GitHub repository is 100% up to date!" -ForegroundColor Green
} else {
    Write-Host "[WARN] Git push could not reach GitHub (offline or auth prompt). Commits are saved locally and will push next time." -ForegroundColor Yellow
}