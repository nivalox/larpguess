# fish completion for larpguess and larp.
# Install as $(datadir)/fish/vendor_completions.d/larpguess.fish
set -l verbs hide read scan info clean menu help version keygen selftest fingerprint update sign verify
complete -c larpguess -n '__fish_is_first_token' -a "$verbs"
complete -c larpguess -l clean -d 'wipe what LarpGuess hid in a cover'
complete -c larpguess -l dry-run -d 'check the message fits, write nothing'
complete -c larpguess -l wipe -d 'read the output back, then remove the cover'
complete -c larpguess -l public -d 'store the message as plain text'
complete -c larpguess -l lo -l larponly -d 'format only LarpGuess reads'
complete -c larpguess -s k -l key -r -d 'passphrase'
complete -c larpguess -s d -l data -r -d 'message file to hide'
complete -c larpguess -s r -l retrieve -d 'extract a hidden message'
complete -c larpguess -s M -l menu -d 'interactive menu'
complete -c larpguess -l no-color -d 'no colour'
complete -c larpguess -s h -l help -d 'print help'
complete -c larpguess -s V -l version -d 'print version'
complete -c larpguess -s o -l output -r -d 'where clean writes its copy'
complete -c larpguess -l strong -d 'Argon2id and ChaCha20-Poly1305'
complete -c larpguess -l classic -d 'old default-key format'
complete -c larp -w larpguess
