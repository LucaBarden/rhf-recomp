# Signing the Windows launcher

Windows SmartScreen warns about any program that is not signed with a certificate from a trusted authority. A
self-signed certificate does not help. The release workflow can sign the launcher through
[SignPath](https://signpath.io), which signs open-source projects for free through the
[SignPath Foundation](https://signpath.org). Until it is set up, releases are published unsigned (and still carry
SHA-256 checksums and build provenance attestations).

## What is already in place

- `.github/workflows/build-launcher.yml` uploads the unsigned `rhf-recomp-launcher-windows-x64.exe`, sends it to
  SignPath, waits for the signed file, checks its Authenticode signature and publishes that one instead.
- The step only runs for releases (`sign: true` in `release.yml`) and only when the repository has the
  `SIGNPATH_API_TOKEN` secret. Without it, everything else runs as before.
- Every release asset gets a build provenance attestation; anyone can check that a download was built by this
  repository's workflow:

  ```sh
  gh attestation verify rhf-recomp-launcher-windows-x64.exe --repo LucaBarden/rhf-recomp
  ```

## Setting it up

1. Apply for the SignPath Foundation's free open-source plan (the project must be public, have a license approved
   by the OSI and publish its releases from CI; this repository does all three).
2. In SignPath, create:
   - a project with the slug `rhf-recomp`, linked to this GitHub repository as a trusted build system,
   - a signing policy `release-signing` with the Foundation's certificate,
   - an artifact configuration `launcher` that signs the one executable inside the uploaded GitHub artifact:

     ```xml
     <artifact-configuration xmlns="http://signpath.io/artifact-configuration/v1">
       <zip-file>
         <pe-file path="rhf-recomp-launcher-windows-x64.exe">
           <authenticode-sign />
         </pe-file>
       </zip-file>
     </artifact-configuration>
     ```
3. In this repository's settings (Secrets and variables, Actions):
   - secret `SIGNPATH_API_TOKEN`: an API token of a SignPath CI user that may submit signing requests,
   - variable `SIGNPATH_ORGANIZATION_ID`: your SignPath organization ID.
   - Optional variables if you chose other names: `SIGNPATH_PROJECT_SLUG`, `SIGNPATH_SIGNING_POLICY_SLUG`,
     `SIGNPATH_ARTIFACT_CONFIGURATION_SLUG`.
4. Push the next tag. The release notes say whether the launcher was signed.

A signature removes the "unknown publisher" warning at once; SmartScreen's reputation for a new certificate still
builds up over the first downloads.

## Alternatives

- **Azure Artifact Signing** (formerly Trusted Signing): a few dollars a month, but identity validation for
  individuals is only available in some countries. It would replace the SignPath step with
  `azure/trusted-signing-action`.
- **A commercial OV or EV certificate**: works with `signtool` in the same place of the workflow; the private key
  must live in a hardware token or a cloud HSM, so it needs a signing service as well.
