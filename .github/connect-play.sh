#!/bin/bash
# Run once, in Google Cloud Shell. Lets this repository's releases reach Google Play's internal
# testers without anyone uploading a file.
#
# No password or key is made. When a release runs, GitHub proves to Google which repository, branch
# and kind of run it is, and gets a pass that ends within the hour. Only a release started on
# purpose on the android-voxel branch of this one repository is let in. What it may do is decided in
# Play Console, by the permissions given to the address printed at the end.
#
# Safe to run again: it goes on from wherever it stopped.
set -euo pipefail
REPO_ID=992951926 # nmoehring/Graphilator, once VknConfig_AndroidTester. A number can't be taken over by renaming.
BRANCH=android-voxel
KEPT="$HOME/chaoscake-play-project"

command -v gcloud > /dev/null || { echo "Run this in Google Cloud Shell, which has gcloud."; exit 1; }

if [ ! -s "$KEPT" ]; then echo "chaos-cake-play-$(openssl rand -hex 3)" > "$KEPT"; fi
PROJECT=$(cat "$KEPT")
ACCOUNT="play-releases@$PROJECT.iam.gserviceaccount.com"
g() { gcloud --quiet --project "$PROJECT" "$@"; }
again() { # New things take Google a moment to notice everywhere
    local i
    for i in 1 2 3 4 5 6 7 8; do "$@" > /dev/null 2> "$KEPT.log" && return; sleep "${PAUSE:-8}"; done
    echo "This didn't work: $*"; cat "$KEPT.log"; exit 1
}

echo "1 of 4  A project of its own, apart from your others"
gcloud projects describe "$PROJECT" > /dev/null 2>&1 || gcloud --quiet projects create "$PROJECT" --name "Chaos Cake releases"

echo "2 of 4  Turning on what it needs (about a minute)"
again g services enable androidpublisher.googleapis.com iam.googleapis.com iamcredentials.googleapis.com sts.googleapis.com

echo "3 of 4  The account that releases"
g iam service-accounts describe "$ACCOUNT" > /dev/null 2>&1 ||
    again g iam service-accounts create play-releases --display-name "Graphilator releases"

echo "4 of 4  Letting in this repository, and nothing else"
g iam workload-identity-pools describe github --location global > /dev/null 2>&1 ||
    again g iam workload-identity-pools create github --location global --display-name GitHub
g iam workload-identity-pools providers describe releases --location global --workload-identity-pool github > /dev/null 2>&1 ||
    again g iam workload-identity-pools providers create-oidc releases --location global --workload-identity-pool github \
        --issuer-uri "https://token.actions.githubusercontent.com" \
        --attribute-mapping "google.subject=assertion.sub,attribute.repository_id=assertion.repository_id" \
        --attribute-condition "assertion.repository_id == '$REPO_ID' && assertion.ref == 'refs/heads/$BRANCH' && assertion.event_name == 'workflow_dispatch'"
NUMBER=$(gcloud projects describe "$PROJECT" --format 'value(projectNumber)')
again g iam service-accounts add-iam-policy-binding "$ACCOUNT" --role roles/iam.workloadIdentityUser \
    --member "principalSet://iam.googleapis.com/projects/$NUMBER/locations/global/workloadIdentityPools/github/attribute.repository_id/$REPO_ID"
rm -f "$KEPT.log"

echo
echo "Done. Neither of these is a secret:"
echo
echo "  Invite this in Play Console:   $ACCOUNT"
echo "  Send this line to Claude:      $NUMBER $ACCOUNT"
