# Sourced by make-release.sh: the name this fork is released under. The scripts in
# steam-frame/ keep Azahar for Frame's, so upstream's changes to them merge; the copies in a release get
# these, which are the program's own (src/common/lightgun_app.h). AZAHARFRAME_* variables stay.
BRAND_NAME="Azahar Lightgun"
BRAND_ID=azaharlightgun
BRAND_FOLDER=AzaharLightgun

# brand FILE...: the names in these files, in place
brand() {
  sed -i -e "s/Azahar for Frame/$BRAND_NAME/g" -e "s/AzaharFrame/$BRAND_FOLDER/g" -e "s/azaharframe/$BRAND_ID/g" "$@"
}
