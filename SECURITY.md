# Security Policy

## Secrets and Credentials

- Never hardcode passwords, access tokens, private keys, or credentials.
- Never commit real `.env` files or private credential files.
- Keep local-only configuration and sensitive files out of version control.
- Use `.env.example` only for non-secret example settings.
- Never include secrets in logs, error messages, test fixtures, or documentation.

## Network Safety

- Bind the development server to `127.0.0.1` by default.
- Do not expose the server publicly without a security review.
- Review input validation, resource limits, and access controls before deployment.

## Vulnerability Reporting

Report suspected vulnerabilities privately to the repository owner rather than
publishing sensitive exploit details before a fix is available.
